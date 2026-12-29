#include "demo_runtime.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace asodu {
namespace {
constexpr double kShiftUpdateStepSeconds = 0.5;
}

DemoRuntime::DemoRuntime(Database& database)
    : database_(database),
      runtime_(database),
      processingRepository_(database),
      reportRepository_(database) {}

bool DemoRuntime::initialize(std::string& error) {
    error.clear();
    initialized_ = false;
    pendingReports_.clear();
    recentReports_.clear();
    lastShiftUpdate_ = 0.0;
    hasShiftUpdate_ = false;
    try {
        std::vector<ProcessingProfile> profiles;
        if (!processingRepository_.loadProfiles(profiles, error))
            return false;
        if (profiles.empty()) {
            error = "no processing profiles; regenerate with tools/migrate_btrieve.py --demo";
            return false;
        }
        std::vector<ComputedDefinition> definitions;
        if (!processingRepository_.loadComputedDefinitions(definitions, error))
            return false;
        if (definitions.empty()) {
            error = "no computed profiles; regenerate with tools/migrate_btrieve.py --demo";
            return false;
        }
        ShiftSchedule schedule;
        if (!processingRepository_.loadShiftConfiguration(
                schedule, baseEpochSeconds_, clockScale_, error))
            return false;
        processing_.setProfiles(std::move(profiles));
        shifts_.configure(schedule, std::move(definitions));
        shifts_.setClock(baseEpochSeconds_, clockScale_);
        if (!reportRepository_.loadReports(200, recentReports_, error))
            return false;
        // Seeding is the only initialization write. Every fallible load and
        // validation above completes first, so a rejected configuration cannot
        // leave newly inserted tags behind.
        if (!runtime_.seedDemoTags(emulator_.channels(), error))
            return false;
        initialized_ = true;
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

bool DemoRuntime::advance(double simulationTime, std::string& error) {
    error.clear();
    if (!initialized_) {
        error = "demo runtime is not initialized";
        return false;
    }
    try {
        emulator_.update(simulationTime);
        processing_.process(emulator_.channels(), simulationTime);
        const bool shiftDue = !hasShiftUpdate_ ||
                              simulationTime < lastShiftUpdate_ ||
                              simulationTime - lastShiftUpdate_ >=
                                  kShiftUpdateStepSeconds;
        if (shiftDue) {
            auto completed = shifts_.update(emulator_.channels(), simulationTime);
            pendingReports_.insert(pendingReports_.end(),
                                   std::make_move_iterator(completed.begin()),
                                   std::make_move_iterator(completed.end()));
            lastShiftUpdate_ = simulationTime;
            hasShiftUpdate_ = true;
        }
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

bool DemoRuntime::persist(double simulationTime, std::string& error) {
    error.clear();
    if (!initialized_) {
        error = "demo runtime is not initialized";
        return false;
    }
    const double sampledAt = std::chrono::duration<double>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    if (!database_.beginTransaction(error))
        return false;

    bool ok = runtime_.saveChannels(emulator_.channels(), simulationTime, error);
    if (ok)
        ok = processingRepository_.saveSamples(
            emulator_.channels(), simulationTime, sampledAt, error);
    if (ok)
        ok = reportRepository_.saveReports(pendingReports_, error);
    std::size_t pruned = 0;
    if (ok) {
        const auto retentionSeconds =
            static_cast<std::int64_t>(shifts_.schedule().retentionDays()) * 24 * 60 * 60;
        ok = reportRepository_.pruneReports(
            demoEpoch(simulationTime) - retentionSeconds, pruned, error);
    }
    if (!database_.finishTransaction(ok, error))
        return false;

    // Publish the in-memory report state only after the single database commit.
    mergeReports(recentReports_, pendingReports_);
    pendingReports_.clear();
    return true;
}

ProcessingSnapshot DemoRuntime::snapshot() const {
    auto result = makeProcessingSnapshot(emulator_.channels(), processing_, shifts_);
    auto reports = recentReports_;
    mergeReports(reports, pendingReports_);
    result.completedReports = std::move(reports);
    return result;
}

std::int64_t DemoRuntime::demoEpoch(double simulationTime) const {
    return baseEpochSeconds_ + static_cast<std::int64_t>(
        std::llround(simulationTime * clockScale_));
}

bool DemoRuntime::sameReport(const ShiftReport& left, const ShiftReport& right) {
    return left.reportCode == right.reportCode &&
           left.shift.year == right.shift.year &&
           left.shift.month == right.shift.month &&
           left.shift.day == right.shift.day &&
           left.shift.shift == right.shift.shift;
}

void DemoRuntime::mergeReports(
    std::vector<ShiftReport>& target, const std::vector<ShiftReport>& source) {
    for (const auto& report : source) {
        const auto existing = std::find_if(
            target.begin(), target.end(), [&](const ShiftReport& item) {
                return sameReport(item, report);
            });
        if (existing == target.end())
            target.push_back(report);
        else
            *existing = report;
    }
    std::sort(target.begin(), target.end(), [](const auto& left, const auto& right) {
        // Measured native reports are the demo's fresh results; imported C6
        // rows have sampleCount == 0 and remain available below them.
        if ((left.sampleCount > 0) != (right.sampleCount > 0))
            return left.sampleCount > 0;
        if (left.periodStart != right.periodStart)
            return left.periodStart > right.periodStart;
        return left.reportCode < right.reportCode;
    });
    if (target.size() > 200)
        target.resize(200);
}

} // namespace asodu
