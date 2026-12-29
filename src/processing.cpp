#include "processing.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace asodu {
namespace {

bool finite(double value) {
    return std::isfinite(value);
}

void requireFinite(double value, const char* field) {
    if (!finite(value))
        throw std::invalid_argument(std::string("non-finite ") + field);
}

void validateOptional(double value, const char* field) {
    if (finite(value))
        return;
    throw std::invalid_argument(std::string("non-finite ") + field);
}

void validatePair(std::optional<double> low, std::optional<double> high,
                  const char* field) {
    if (low)
        validateOptional(*low, field);
    if (high)
        validateOptional(*high, field);
    if (low && high && *low >= *high)
        throw std::invalid_argument(std::string("unordered ") + field);
}

void validateSetpoints(const SetpointLimits& limits) {
    validatePair(limits.validityLow, limits.validityHigh, "validity limits");
    validatePair(limits.regulationLow, limits.regulationHigh,
                 "regulation limits");
    validatePair(limits.rateLow, limits.rateHigh, "rate limits");
}

bool outside(double value, std::optional<double> low,
             std::optional<double> high) {
    return (low && value < *low) || (high && value > *high);
}

const Channel* findChannel(const std::vector<Channel>& channels,
                           const std::string& code) {
    const auto it = std::find_if(channels.begin(), channels.end(),
                                 [&](const Channel& channel) {
                                     return channel.code == code;
                                 });
    return it == channels.end() ? nullptr : &*it;
}

std::int64_t dayStart(std::int64_t epochSeconds) {
    constexpr std::int64_t daySeconds = 24 * 60 * 60;
    std::int64_t remainder = epochSeconds % daySeconds;
    if (remainder < 0)
        remainder += daySeconds;
    return epochSeconds - remainder;
}

std::int64_t makeEpoch(int year, unsigned month, unsigned day,
                       int hour, int minute) {
    using namespace std::chrono;
    const year_month_day date{std::chrono::year{year},
                              std::chrono::month{month},
                              std::chrono::day{day}};
    const auto time = sys_days{date} + hours{hour} + minutes{minute};
    return duration_cast<seconds>(time.time_since_epoch()).count();
}

std::string minuteLabel(int minute) {
    std::ostringstream out;
    out << std::setfill('0') << std::setw(2) << (minute / 60) << ':'
        << std::setw(2) << (minute % 60);
    return out.str();
}

} // namespace

double ScalingModel::filter(double raw, double previousFiltered,
                            bool hasPrevious, double coefficient) {
    requireFinite(raw, "raw sample");
    requireFinite(coefficient, "filter coefficient");
    if (coefficient < 0.0 || coefficient > 1.0)
        throw std::invalid_argument("filter coefficient must be in [0, 1]");
    // The first sample has no history. Subsequent samples use the legacy
    // weighting k*raw + (1-k)*previous.
    if (!hasPrevious)
        return raw;
    requireFinite(previousFiltered, "previous filtered sample");
    return coefficient * raw + (1.0 - coefficient) * previousFiltered;
}

ScaledValue ScalingModel::scale(double raw, double previousFiltered,
                                bool hasPrevious,
                                const ScalingPassport& p) {
    ScaledValue result;
    try {
        requireFinite(p.lbk, "lbk");
        requireFinite(p.hbk, "hbk");
        requireFinite(p.lbe, "lbe");
        requireFinite(p.hbe, "hbe");
        requireFinite(p.bkb, "bkb");
        requireFinite(p.bkc, "bkc");
        requireFinite(p.bkd, "bkd");
        requireFinite(p.bke, "bke");
        requireFinite(p.kFtr, "k_ftr");
        result.filteredRaw = filter(raw, previousFiltered, hasPrevious, p.kFtr);
        result.hasFilteredValue = true;

        // Obtain_Signal() clamps the filtered code value to lbk from below.
        // It does not apply an upper clamp in this branch.
        const double f = std::max(result.filteredRaw, p.lbk);
        if (p.hbk != 0.0) {
            const double zn = p.lbk - p.hbk;
            if (std::abs(zn) < 0.0001) {
                result.error = "effectively zero scaling span";
                return result;
            }
            const double chsl = p.lbk * p.hbe - p.hbk * p.lbe +
                                (p.lbe - p.hbe) * f;
            result.value = chsl / zn;
        } else {
            if (p.bke != 0.0 && f < 0.0) {
                result.error = "negative square-root input";
                return result;
            }
            result.value = p.lbe + f * (p.bkb + f * (p.bkc + f * p.bkd));
            if (p.bke != 0.0)
                result.value += p.bke * std::sqrt(f);
        }
        if (!finite(result.value)) {
            result.error = "non-finite scaled value";
            result.value = 0.0;
            return result;
        }
        result.valid = true;
    } catch (const std::exception& error) {
        result.valid = false;
        result.value = 0.0;
        result.error = error.what();
    }
    return result;
}

void ProcessingEngine::setProfiles(std::vector<ProcessingProfile> profiles) {
    std::map<std::string, ProcessingProfile> checked;
    for (auto& profile : profiles) {
        if (profile.tagCode.empty())
            throw std::invalid_argument("processing profile tag is empty");
        if (checked.find(profile.tagCode) != checked.end())
            throw std::invalid_argument("duplicate processing profile: " +
                                        profile.tagCode);
        const auto& p = profile.scaling;
        requireFinite(p.lbk, "lbk");
        requireFinite(p.hbk, "hbk");
        requireFinite(p.lbe, "lbe");
        requireFinite(p.hbe, "hbe");
        requireFinite(p.bkb, "bkb");
        requireFinite(p.bkc, "bkc");
        requireFinite(p.bkd, "bkd");
        requireFinite(p.bke, "bke");
        requireFinite(p.kFtr, "k_ftr");
        if (p.kFtr < 0.0 || p.kFtr > 1.0)
            throw std::invalid_argument("filter coefficient must be in [0, 1]");
        validateSetpoints(profile.activeSetpoints);
        validateSetpoints(profile.legacySetpoints);
        checked.emplace(profile.tagCode, std::move(profile));
    }
    profiles_ = std::move(checked);
    reset();
}

void ProcessingEngine::reset() {
    rateHistory_.clear();
}

void ProcessingEngine::process(std::vector<Channel>& channels,
                               double simulationTime) {
    if (!finite(simulationTime))
        throw std::invalid_argument("non-finite simulation time");

    for (auto& channel : channels) {
        if (channel.discrete) {
            channel.alarms = AlarmState{};
            channel.alarms.processingValid = finite(channel.rawValue);
            if (channel.alarms.processingValid) {
                channel.value = channel.rawValue;
                channel.filteredValue = channel.rawValue;
                channel.hasFilteredSample = true;
            } else {
                channel.value = 0.0;
                channel.filteredValue = 0.0;
                channel.hasFilteredSample = false;
                channel.alarms.error = "non-finite discrete sample";
            }
            channel.alarms.regulation =
                channel.alarmWhenOn && channel.value > 0.5;
            continue;
        }

        const auto profileIt = profiles_.find(channel.code);
        if (profileIt == profiles_.end() || !profileIt->second.enabled) {
            channel.value = channel.rawValue;
            channel.filteredValue = channel.rawValue;
            channel.hasFilteredSample = false;
            channel.hasLowLimit = false;
            channel.hasHighLimit = false;
            channel.alarms = AlarmState{};
            channel.alarms.processingValid = false;
            channel.alarms.error = profileIt == profiles_.end()
                                       ? "missing processing profile"
                                       : "processing profile disabled";
            rateHistory_[channel.code] = RateHistory{};
            continue;
        }

        const auto& profile = profileIt->second;
        const auto& limits = profile.activeSetpoints;
        channel.hasLowLimit = limits.regulationLow.has_value();
        channel.hasHighLimit = limits.regulationHigh.has_value();
        const ScaledValue scaled = ScalingModel::scale(
            channel.rawValue, channel.filteredValue,
            channel.hasFilteredSample, profile.scaling);
        if (scaled.hasFilteredValue && finite(scaled.filteredRaw)) {
            channel.filteredValue = scaled.filteredRaw;
            channel.hasFilteredSample = true;
        } else {
            channel.filteredValue = 0.0;
            channel.hasFilteredSample = false;
        }
        channel.alarms = AlarmState{};
        if (!scaled.valid) {
            channel.value = 0.0;
            channel.alarms.processingValid = false;
            channel.alarms.error = scaled.error;
            rateHistory_[channel.code] = RateHistory{};
            continue;
        }

        channel.value = scaled.value;
        channel.alarms.validity =
            outside(channel.value, limits.validityLow, limits.validityHigh);
        channel.alarms.regulation =
            outside(channel.value, limits.regulationLow, limits.regulationHigh);
        if (limits.regulationLow && limits.regulationHigh &&
            *limits.regulationLow < *limits.regulationHigh) {
            channel.lowLimit = *limits.regulationLow;
            channel.highLimit = *limits.regulationHigh;
        }

        auto& history = rateHistory_[channel.code];
        if (history.valid) {
            const double dt = simulationTime - history.time;
            if (dt > 0.0) {
                const double rate = (channel.value - history.value) / dt;
                channel.alarms.rate =
                    outside(rate, limits.rateLow, limits.rateHigh);
            } else if (dt < 0.0) {
                history.valid = false;
            }
        }
        history.value = channel.value;
        history.time = simulationTime;
        history.valid = true;
    }
}

ComputedMode computedModeFromFlags(unsigned flags) {
    return (flags & 0x40U) != 0 ? ComputedMode::Average
                                : ComputedMode::Integral;
}

void ComputedEngine::setDefinitions(
    std::vector<ComputedDefinition> definitions) {
    std::vector<ComputedDefinition> checked;
    for (const auto& definition : definitions) {
        if (definition.reportCode.empty() || definition.baseTagCode.empty())
            throw std::invalid_argument("computed report and base tag are required");
        if (definition.countMax < 0 || definition.archiveMax < 0 ||
            definition.archiveDepth < 0)
            throw std::invalid_argument("computed counters must be non-negative");
        validatePair(definition.regulationLow, definition.regulationHigh,
                     "computed regulation limits");
        if ((definition.legacyFlags & 0x48U) != 0 &&
            definition.mode != computedModeFromFlags(definition.legacyFlags))
            throw std::invalid_argument("computed mode conflicts with G10 flags: " +
                                        definition.reportCode);
        const auto duplicate = std::find_if(
            checked.begin(), checked.end(), [&](const ComputedDefinition& other) {
                return other.reportCode == definition.reportCode;
            });
        if (duplicate != checked.end())
            throw std::invalid_argument("duplicate computed report: " +
                                        definition.reportCode);
        checked.push_back(definition);
    }
    definitions_ = std::move(checked);
    states_.clear();
    values_.clear();
    for (const auto& definition : definitions_) {
        states_.push_back(State{});
        states_.back().definition = definition;
        values_.push_back(makeValue(states_.back()));
        if (!definition.enabled) {
            states_.back().valid = false;
            states_.back().error = "disabled";
            values_.back() = makeValue(states_.back());
        }
    }
}

ComputedValue ComputedEngine::makeValue(const State& state) {
    ComputedValue value;
    value.reportCode = state.definition.reportCode;
    value.legacyKey = state.definition.legacyKey;
    value.baseTagCode = state.definition.baseTagCode;
    value.mode = state.definition.mode;
    value.archiveEnabled = state.definition.archiveEnabled;
    value.sampleCount = state.count;
    value.valid = state.valid && state.count > 0;
    value.error = state.error;
    if (state.count > 0) {
        value.value = state.definition.mode == ComputedMode::Average
                          ? state.sum / static_cast<double>(state.count)
                          : state.integral;
        if (!finite(value.value)) {
            value.valid = false;
            value.error = "non-finite computed value";
        }
    } else if (value.error.empty()) {
        value.error = state.definition.enabled ? "no samples" : "disabled";
    }
    return value;
}

void ComputedEngine::clearAccumulation(State& state) {
    state.sum = 0.0;
    state.integral = 0.0;
    state.count = 0;
    state.counter = 0;
    state.lastTime = 0.0;
    state.hasLastTime = false;
    state.valid = state.definition.enabled;
    state.error = state.definition.enabled ? "" : "disabled";
}

void ComputedEngine::update(const std::vector<Channel>& channels,
                            double simulationTime) {
    if (!finite(simulationTime))
        throw std::invalid_argument("non-finite simulation time");
    for (std::size_t i = 0; i < states_.size(); ++i) {
        auto& state = states_[i];
        const auto& definition = state.definition;
        if (!definition.enabled) {
            values_[i] = makeValue(state);
            continue;
        }

        // Preserve the legacy Count < Count_Mx throttle. The counter resets
        // after processing, so countMax == 1 alternates skip/process calls.
        if (state.counter < definition.countMax) {
            ++state.counter;
            values_[i] = makeValue(state);
            continue;
        }
        state.counter = 0;

        const Channel* base = findChannel(channels, definition.baseTagCode);
        if (base == nullptr) {
            state.valid = false;
            state.error = "base tag not found";
            state.hasLastTime = false;
            values_[i] = makeValue(state);
            continue;
        }
        if (!base->alarms.processingValid || !finite(base->value)) {
            state.valid = false;
            state.error = "base sample invalid";
            state.hasLastTime = false;
            values_[i] = makeValue(state);
            continue;
        }

        state.valid = true;
        state.error.clear();
        ++state.count;
        if (definition.mode == ComputedMode::Average) {
            // Legacy checks A != 0 first, so average wins if both flags are set.
            state.sum += base->value;
        } else {
            if (!state.hasLastTime) {
                state.lastTime = simulationTime;
                state.hasLastTime = true;
            } else {
                const double dt = simulationTime - state.lastTime;
                if (dt > 0.0)
                    state.integral += base->value * dt / 3600.0;
                state.lastTime = simulationTime;
            }
        }
        values_[i] = makeValue(state);
    }
}

std::vector<ComputedValue> ComputedEngine::finalize() {
    std::vector<ComputedValue> result;
    result.reserve(states_.size());
    for (std::size_t i = 0; i < states_.size(); ++i) {
        result.push_back(makeValue(states_[i]));
        clearAccumulation(states_[i]);
        values_[i] = makeValue(states_[i]);
    }
    return result;
}

void ComputedEngine::reset() {
    for (std::size_t i = 0; i < states_.size(); ++i) {
        clearAccumulation(states_[i]);
        values_[i] = makeValue(states_[i]);
    }
}

void ShiftSchedule::setSlots(std::vector<ShiftSlot> slots) {
    for (const auto& slot : slots) {
        if (slot.startMinute < 0 || slot.startMinute >= 24 * 60 ||
            slot.endMinute < 0 || slot.endMinute > 24 * 60)
            throw std::invalid_argument("shift minute outside [0, 1440]");
    }
    slots_ = std::move(slots);
}

void ShiftSchedule::setRetentionDays(int days) {
    if (days <= 0)
        throw std::invalid_argument("retention days must be positive");
    retentionDays_ = days;
}

std::optional<ShiftId> ShiftSchedule::at(std::int64_t epochSeconds) const {
    constexpr std::int64_t daySeconds = 24 * 60 * 60;
    const std::int64_t startOfDay = dayStart(epochSeconds);
    const int minute = static_cast<int>((epochSeconds - startOfDay) / 60);
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        const auto& slot = slots_[i];
        if (slot.startMinute == slot.endMinute)
            continue;
        const bool overnight = slot.startMinute > slot.endMinute;
        const bool matches = overnight
                                 ? (minute >= slot.startMinute ||
                                    minute < slot.endMinute)
                                 : (minute >= slot.startMinute &&
                                    minute < slot.endMinute);
        if (!matches)
            continue;
        const bool afterMidnight = overnight && minute < slot.endMinute;
        const std::int64_t reportDay =
            startOfDay - (afterMidnight ? daySeconds : 0);
        const auto date = std::chrono::sys_days{
            std::chrono::year_month_day{
                std::chrono::year{1970}, std::chrono::month{1},
                std::chrono::day{1}}} +
            std::chrono::seconds{reportDay};
        const std::chrono::year_month_day ymd{
            std::chrono::floor<std::chrono::days>(date)};
        ShiftId id;
        id.year = static_cast<int>(ymd.year());
        id.month = static_cast<unsigned>(ymd.month());
        id.day = static_cast<unsigned>(ymd.day());
        id.shift = static_cast<int>(i + 1);
        id.startMinute = slot.startMinute;
        id.endMinute = slot.endMinute;
        id.epochSeconds = reportDay + slot.startMinute * 60;
        return id;
    }
    return std::nullopt;
}

ShiftReportService::ShiftReportService()
    : baseEpochSeconds_(makeEpoch(1995, 3, 1, 15, 8)) {}

void ShiftReportService::configure(
    ShiftSchedule schedule, std::vector<ComputedDefinition> definitions) {
    schedule_ = std::move(schedule);
    computed_.setDefinitions(std::move(definitions));
    reset();
}

void ShiftReportService::setClock(std::int64_t baseEpochSeconds, double scale) {
    if (!finite(scale) || scale <= 0.0)
        throw std::invalid_argument("clock scale must be finite and positive");
    baseEpochSeconds_ = baseEpochSeconds;
    clockScale_ = scale;
    reset();
}

std::string ShiftReportService::currentShiftLabel() const {
    if (!currentShift_)
        return "No active shift";
    std::ostringstream out;
    out << std::setfill('0') << std::setw(4) << currentShift_->year << '-'
        << std::setw(2) << currentShift_->month << '-' << std::setw(2)
        << currentShift_->day << " shift " << currentShift_->shift << ' '
        << minuteLabel(currentShift_->startMinute) << '-'
        << minuteLabel(currentShift_->endMinute) << " UTC";
    return out.str();
}

std::vector<ShiftReport> ShiftReportService::update(
    const std::vector<Channel>& channels, double simulationTime) {
    if (!finite(simulationTime))
        throw std::invalid_argument("non-finite simulation time");
    const auto timestamp = baseEpochSeconds_ +
        static_cast<std::int64_t>(std::llround(simulationTime * clockScale_));
    const auto next = schedule_.at(timestamp);
    const bool same = currentShift_.has_value() == next.has_value() &&
                      (!next || *currentShift_ == *next);
    std::vector<ShiftReport> finished;
    if (!same) {
        if (currentShift_) {
            const auto finalValues = computed_.finalize();
            for (const auto& value : finalValues) {
                if (!value.valid || value.sampleCount == 0 ||
                    !finite(value.value))
                    continue;
                ShiftReport report;
                report.shift = *currentShift_;
                report.reportCode = value.reportCode;
                report.legacyKey = value.legacyKey;
                report.value = value.value;
                report.sampleCount = value.sampleCount;
                report.periodStart = currentShift_->epochSeconds;
                report.periodEnd = timestamp;
                finished.push_back(report);
                completedReports_.push_back(report);
            }
        } else {
            // Samples collected outside a shift must not leak into the next one.
            computed_.reset();
        }
        currentShift_ = next;
    }
    computed_.update(channels, simulationTime);
    return finished;
}

void ShiftReportService::reset() {
    computed_.reset();
    currentShift_.reset();
    completedReports_.clear();
}

ProcessingSnapshot makeProcessingSnapshot(
    const std::vector<Channel>& channels, const ProcessingEngine& processing,
    const ShiftReportService& shifts) {
    ProcessingSnapshot snapshot;
    snapshot.rows.reserve(channels.size());
    for (const auto& channel : channels) {
        ProcessingRow row;
        row.code = channel.code;
        row.name = channel.name;
        row.rawValue = channel.rawValue;
        row.filteredValue = channel.filteredValue;
        row.value = channel.value;
        row.lowLimit = channel.lowLimit;
        row.highLimit = channel.highLimit;
        row.hasLowLimit = channel.hasLowLimit;
        row.hasHighLimit = channel.hasHighLimit;
        row.discrete = channel.discrete;
        row.alarm = channel.alarm();
        row.alarms = channel.alarms;
        const auto profile = processing.profiles().find(channel.code);
        row.setpointSource = channel.discrete
                                 ? "discrete"
                                 : (profile == processing.profiles().end()
                                        ? "unmapped"
                                        : profile->second.setpointSource);
        snapshot.rows.push_back(std::move(row));
    }
    snapshot.computed = shifts.computed().values();
    snapshot.shiftLabel = shifts.currentShiftLabel();
    snapshot.completedReports = shifts.completedReports();
    return snapshot;
}

} // namespace asodu
