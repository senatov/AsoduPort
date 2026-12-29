#include "database.h"
#include "demo_runtime.h"
#include "emulator.h"
#include "ffi/demo_ffi.h"
#include "legacy_repository.h"
#include "layout.h"
#include "mimic_model.h"
#include "processing.h"
#include "processing_repository.h"
#include "runtime_repository.h"
#include "shift_repository.h"
#include "slide.h"
#include "sqlite_utils.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

namespace fs = std::filesystem;

namespace {

void require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

fs::path temporaryDirectory() {
    return fs::temp_directory_path() /
           ("asodu-core-tests-" + std::to_string(static_cast<long long>(getpid())));
}

void writeFile(const fs::path& path, const std::string& content) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    require(static_cast<bool>(output), "cannot write test file");
    output << content;
}

void testSlides(const fs::path& temp) {
    struct Expected {
        int width;
        int height;
        std::size_t lines;
        std::size_t polygons;
    };
    const std::array<Expected, 5> expected{{
        {572, 414, 1047, 215},
        {572, 414, 1002, 212},
        {572, 414, 802, 236},
        {572, 430, 1311, 435},
        {572, 414, 792, 253},
    }};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        char name[32];
        std::snprintf(name, sizeof name, "mel_%02zu.json", i + 1);
        asodu::Slide slide;
        require(slide.load((fs::path(ASODU_DATA_DIR) / name).string()),
                std::string("cannot load ") + name);
        require(slide.width() == expected[i].width &&
                    slide.height() == expected[i].height &&
                    slide.lines().size() == expected[i].lines &&
                    slide.polygons().size() == expected[i].polygons,
                std::string("unexpected vector counts for ") + name);
    }

    asodu::Slide preserved;
    require(preserved.load((fs::path(ASODU_DATA_DIR) / "mel_01.json").string()),
            "cannot load preservation fixture");
    const int oldWidth = preserved.width();
    const std::size_t oldLines = preserved.lines().size();
    const std::array<std::string, 6> malformed{{
        R"({"format":"wrong","width":10,"height":10,"lines":[],"polygons":[]})",
        R"({"format":"asodu-vector-1","width":1.5,"height":10,"lines":[],"polygons":[]})",
        R"({"format":"asodu-vector-1","width":10,"width":11,"height":10,"lines":[],"polygons":[]})",
        R"({"format":"asodu-vector-1","width":10,"height":10,"lines":{},"polygons":[]})",
        R"({"format":"asodu-vector-1","width":10,"height":10,"lines":[],"polygons":[]}) trailing",
        R"({"format":"asodu-vector-1","width":10,"height":10,"lines":[],"polygons":[)",
    }};
    for (std::size_t i = 0; i < malformed.size(); ++i) {
        const fs::path path = temp / ("malformed-" + std::to_string(i) + ".json");
        writeFile(path, malformed[i]);
        require(!preserved.load(path.string()), "malformed JSON was accepted");
        require(preserved.width() == oldWidth && preserved.lines().size() == oldLines,
                "failed load partially replaced the current slide");
    }
}

void testChannelValidation() {
    bool emptyRejected = false;
    try {
        asodu::Channel channel(asodu::ChannelConfig{"", "empty", 0.0, 1.0});
        (void)channel;
    } catch (const std::invalid_argument&) {
        emptyRejected = true;
    }
    require(emptyRejected, "empty channel code was accepted");

    bool limitsRejected = false;
    try {
        asodu::Channel channel(asodu::ChannelConfig{"X", "bad limits", 2.0, 1.0});
        (void)channel;
    } catch (const std::invalid_argument&) {
        limitsRejected = true;
    }
    require(limitsRejected, "unordered channel limits were accepted");
}

void requireNear(double actual, double expected, double tolerance,
                 const std::string& message) {
    require(std::isfinite(actual) && std::abs(actual - expected) <= tolerance,
            message);
}

int queryInt(asodu::Database& database, const char* sqlText) {
    asodu::sql::Statement statement;
    std::string error;
    require(asodu::sql::prepare(database.handle(), sqlText, statement, error), error);
    require(sqlite3_step(statement.value) == SQLITE_ROW, "query returned no row");
    return sqlite3_column_int(statement.value, 0);
}

asodu::Channel testChannel(const std::string& code, double value) {
    asodu::Channel channel(asodu::ChannelConfig{code, code, 0.0, 100.0});
    channel.value = value;
    channel.rawValue = value;
    channel.alarms.processingValid = true;
    return channel;
}

asodu::ProcessingProfile identityProfile(const std::string& code) {
    asodu::ProcessingProfile profile;
    profile.tagCode = code;
    profile.legacyKey = "test";
    profile.scaling.hbk = 1.0;
    profile.scaling.hbe = 1.0;
    profile.scaling.kFtr = 1.0; // legacy pass-through: all weight on raw
    return profile;
}

std::int64_t testEpoch(int year, unsigned month, unsigned day,
                       int hour, int minute) {
    using namespace std::chrono;
    const year_month_day date{std::chrono::year{year},
                              std::chrono::month{month},
                              std::chrono::day{day}};
    return duration_cast<seconds>(
               (sys_days{date} + hours{hour} + minutes{minute})
                   .time_since_epoch())
        .count();
}

void testEmulatorDynamics(const fs::path& temp) {
    const fs::path databasePath = temp / "emulator-dynamics.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), databasePath,
                  fs::copy_options::overwrite_existing);
    asodu::Database database(databasePath.string());
    std::string error;
    require(database.open(error), error);
    asodu::ProcessingRepository repository(database);
    std::vector<asodu::ProcessingProfile> profiles;
    require(repository.loadProfiles(profiles, error), error);
    asodu::ProcessingEngine processing;
    processing.setProfiles(std::move(profiles));

    constexpr std::uint32_t seed = 0x00c0ffeeu;
    asodu::TelemetryEmulator emulator(seed);
    asodu::TelemetryEmulator replay(seed);
    std::array<std::vector<double>, 6> samples;
    for (int step = 0; step <= 600; ++step) {
        const double time = step * 0.5;
        emulator.update(time);
        replay.update(time);
        require(emulator.channels().size() == 9 &&
                    replay.channels().size() == emulator.channels().size(),
                "emulator channel count changed");
        for (std::size_t index = 0; index < emulator.channels().size(); ++index) {
            requireNear(emulator.channels()[index].rawValue,
                        replay.channels()[index].rawValue, 0.0,
                        "equal seeds did not reproduce the channel stream");
        }
        processing.process(emulator.channels(), time);
        for (std::size_t index = 0; index < samples.size(); ++index) {
            const double value = emulator.channels()[index].value;
            require(std::isfinite(value), "non-finite engineered emulator value");
            samples[index].push_back(value);
        }
    }

    std::array<double, 6> means{};
    std::array<double, 6> variances{};
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const auto& values = samples[index];
        means[index] = std::accumulate(values.begin(), values.end(), 0.0) /
                       static_cast<double>(values.size());
        for (const double value : values) {
            const double delta = value - means[index];
            variances[index] += delta * delta;
        }
        variances[index] /= static_cast<double>(values.size());
        require(variances[index] > 1e-8, "emulator channel has no dynamic variation");
    }

    const std::array<std::pair<double, double>, 6> expectedMeans{{
        {65.0, 82.0},  // T-101, degrees C
        {3.4, 5.0},    // P-101, bar
        {100.0, 140.0},// F-101, flow units
        {50.0, 70.0},  // L-101, percent
        {1.2, 2.8},    // V-101, vibration units
        {40.0, 54.0},  // X-101, auxiliary units
    }};
    for (std::size_t index = 0; index < means.size(); ++index) {
        require(means[index] >= expectedMeans[index].first &&
                    means[index] <= expectedMeans[index].second,
                emulator.channels()[index].code +
                    " left its realistic working range: " +
                    std::to_string(means[index]));
    }

    for (std::size_t left = 0; left < samples.size(); ++left) {
        for (std::size_t right = left + 1; right < samples.size(); ++right) {
            double covariance = 0.0;
            for (std::size_t index = 0; index < samples[left].size(); ++index) {
                covariance +=
                    (samples[left][index] - means[left]) *
                    (samples[right][index] - means[right]);
            }
            covariance /= static_cast<double>(samples[left].size());
            const double correlation =
                covariance / std::sqrt(variances[left] * variances[right]);
            require(std::abs(correlation) < 0.80,
                    emulator.channels()[left].code + " and " +
                        emulator.channels()[right].code +
                        " are unexpectedly synchronized: " +
                        std::to_string(correlation));
        }
    }
    fs::remove(databasePath);
}

void testScalingAndSetpoints() {
    asodu::ScalingPassport linear;
    linear.hbk = 10.24;
    linear.hbe = 100.0;
    linear.kFtr = 0.0;
    auto scaled = asodu::ScalingModel::scale(5.12, 0.0, false, linear);
    require(scaled.valid, "linear G8 scaling was rejected");
    requireNear(scaled.value, 50.0, 1e-9, "linear G8 formula mismatch");

    linear.kFtr = 0.25;
    scaled = asodu::ScalingModel::scale(2.0, 0.0, false, linear);
    require(scaled.valid, "first filtered sample was rejected");
    requireNear(scaled.filteredRaw, 2.0, 1e-12,
                "first sample should initialize the filter");
    scaled = asodu::ScalingModel::scale(4.0, scaled.filteredRaw, true, linear);
    requireNear(scaled.filteredRaw, 2.5, 1e-12,
                "legacy filter weighting mismatch");
    requireNear(scaled.value, 250.0 / 10.24, 1e-9,
                "filtered linear scaling mismatch");

    asodu::ScalingPassport squareRoot;
    squareRoot.bke = 100.0;
    squareRoot.kFtr = 0.0;
    scaled = asodu::ScalingModel::scale(0.56, 0.0, false, squareRoot);
    require(scaled.valid, "square-root G8 scaling was rejected");
    requireNear(scaled.value, 100.0 * std::sqrt(0.56), 1e-9,
                "square-root G8 formula mismatch");
    squareRoot.lbk = 0.6;
    scaled = asodu::ScalingModel::scale(0.5, 0.0, false, squareRoot);
    requireNear(scaled.value, 100.0 * std::sqrt(0.6), 1e-9,
                "legacy lower clamp was not applied before scaling");
    squareRoot.lbk = -10.0;
    scaled = asodu::ScalingModel::scale(-1.0, 0.0, false, squareRoot);
    require(!scaled.valid && scaled.error.find("square-root") != std::string::npos,
            "negative square-root input was not reported");

    asodu::ScalingPassport zeroSpan;
    zeroSpan.lbk = 1.0;
    zeroSpan.hbk = 1.0;
    zeroSpan.hbe = 100.0;
    scaled = asodu::ScalingModel::scale(1.0, 0.0, false, zeroSpan);
    require(!scaled.valid && scaled.error.find("zero") != std::string::npos,
            "zero scaling span was not rejected");
    scaled = asodu::ScalingModel::scale(
        std::numeric_limits<double>::quiet_NaN(), 0.0, false, linear);
    require(!scaled.valid, "non-finite raw sample was accepted");

    auto filterProfile = identityProfile("F");
    filterProfile.scaling.kFtr = 0.5;
    asodu::ProcessingEngine filterProcessing;
    filterProcessing.setProfiles({filterProfile});
    std::vector<asodu::Channel> filtered{testChannel("F", 1.0)};
    filtered[0].rawValue = std::numeric_limits<double>::quiet_NaN();
    filterProcessing.process(filtered, 0.0);
    require(!filtered[0].alarms.processingValid &&
                !filtered[0].hasFilteredSample,
            "invalid raw sample contaminated filter history");
    filtered[0].rawValue = 2.0;
    filterProcessing.process(filtered, 1.0);
    requireNear(filtered[0].filteredValue, 2.0, 1e-12,
                "valid sample after an error did not reinitialize the filter");
    std::vector<asodu::Channel> discrete{testChannel("D", 1.0)};
    discrete[0].discrete = true;
    discrete[0].rawValue = std::numeric_limits<double>::quiet_NaN();
    filterProcessing.process(discrete, 2.0);
    require(!discrete[0].alarms.processingValid &&
                std::isfinite(discrete[0].value) && discrete[0].value == 0.0 &&
                discrete[0].alarm(),
            "non-finite discrete sample did not fail safe");
    std::vector<asodu::Channel> emergency{testChannel("AL-01", 1.0)};
    emergency[0].discrete = true;
    emergency[0].alarmWhenOn = true;
    emergency[0].rawValue = std::numeric_limits<double>::infinity();
    filterProcessing.process(emergency, 3.0);
    require(!emergency[0].alarms.processingValid && emergency[0].alarm(),
            "invalid emergency-stop input did not raise the aggregate alarm");

    auto profile = identityProfile("A");
    profile.activeSetpoints.validityLow = 0.0;
    profile.activeSetpoints.validityHigh = 10.0;
    profile.activeSetpoints.regulationLow = 2.0;
    profile.activeSetpoints.regulationHigh = 8.0;
    profile.activeSetpoints.rateLow = -1.0;
    profile.activeSetpoints.rateHigh = 1.0;
    asodu::ProcessingEngine processing;
    processing.setProfiles({profile});
    std::vector<asodu::Channel> channels{testChannel("A", 5.0)};
    processing.process(channels, 0.0);
    requireNear(channels[0].value, 5.0, 1e-12,
                "identity processing changed the sample");
    require(!channels[0].alarm(), "valid sample raised an alarm");
    requireNear(channels[0].lowLimit, 2.0, 1e-12,
                "active lower regulation setpoint was not applied");
    requireNear(channels[0].highLimit, 8.0, 1e-12,
                "active upper regulation setpoint was not applied");
    require(channels[0].hasLowLimit && channels[0].hasHighLimit,
            "paired active setpoint presence was not exported");

    channels[0].rawValue = 9.0;
    processing.process(channels, 1.0);
    require(channels[0].alarms.regulation && channels[0].alarms.rate &&
                !channels[0].alarms.validity,
            "regulation/rate setpoint evaluation mismatch");
    channels[0].rawValue = 11.0;
    processing.process(channels, 2.0);
    require(channels[0].alarms.validity && channels[0].alarms.regulation &&
                channels[0].alarms.rate,
            "validity setpoint was not evaluated");
    channels[0].rawValue = 5.0;
    processing.process(channels, 3.0);
    require(channels[0].alarms.rate && !channels[0].alarms.validity &&
                !channels[0].alarms.regulation,
            "negative rate limit was not evaluated");

    asodu::ProcessingEngine unsetProcessing;
    unsetProcessing.setProfiles({identityProfile("U")});
    std::vector<asodu::Channel> unset{testChannel("U", 100.0)};
    unsetProcessing.process(unset, 0.0);
    require(!unset[0].alarm() && !unset[0].alarms.validity &&
                !unset[0].alarms.regulation && !unset[0].alarms.rate &&
                !unset[0].hasLowLimit && !unset[0].hasHighLimit,
            "unset setpoints were treated as configured zero limits");
    auto oneSidedProfile = identityProfile("U");
    oneSidedProfile.activeSetpoints.regulationLow = 2.0;
    unsetProcessing.setProfiles({oneSidedProfile});
    std::vector<asodu::Channel> oneSided{testChannel("U", 5.0)};
    unsetProcessing.process(oneSided, 1.0);
    require(oneSided[0].hasLowLimit && !oneSided[0].hasHighLimit &&
                !oneSided[0].alarms.regulation,
            "one-sided active setpoint presence/evaluation mismatch");
    std::vector<asodu::Channel> missing{testChannel("missing", 1.0)};
    unsetProcessing.process(missing, 0.0);
    require(!missing[0].alarms.processingValid && !missing[0].hasLowLimit &&
                !missing[0].hasHighLimit,
            "missing processing profile was silently accepted");
}

void testComputedValues() {
    require(asodu::computedModeFromFlags(0xC0) ==
                asodu::ComputedMode::Average &&
                asodu::computedModeFromFlags(0x88) ==
                    asodu::ComputedMode::Integral,
            "G10 average precedence was not preserved");

    asodu::ComputedDefinition conflict;
    conflict.reportCode = "R-conflict";
    conflict.baseTagCode = "F";
    conflict.legacyFlags = 0xC0;
    conflict.mode = asodu::ComputedMode::Integral;
    bool conflictRejected = false;
    try {
        asodu::ComputedEngine invalid;
        invalid.setDefinitions({conflict});
    } catch (const std::invalid_argument&) {
        conflictRejected = true;
    }
    require(conflictRejected, "G10 mode/flags conflict was accepted");

    asodu::ComputedDefinition average;
    average.reportCode = "R-A";
    average.baseTagCode = "F";
    average.legacyFlags = 0xC0;
    average.mode = asodu::ComputedMode::Average;
    average.countMax = 0;
    asodu::ComputedDefinition integral;
    integral.reportCode = "R-I";
    integral.baseTagCode = "F";
    integral.legacyFlags = 0x88;
    integral.mode = asodu::ComputedMode::Integral;
    integral.countMax = 0;
    asodu::ComputedEngine computed;
    computed.setDefinitions({average, integral});
    auto channel = testChannel("F", 10.0);
    computed.update({channel}, 0.0);
    requireNear(computed.values()[0].value, 10.0, 1e-12,
                "first average sample mismatch");
    requireNear(computed.values()[1].value, 0.0, 1e-12,
                "integral should initialize its clock on the first sample");
    channel.value = 20.0;
    computed.update({channel}, 1.0);
    requireNear(computed.values()[0].value, 15.0, 1e-12,
                "running average mismatch");
    requireNear(computed.values()[1].value, 20.0 / 3600.0, 1e-12,
                "integral delta/3600 mismatch");
    channel.value = 30.0;
    computed.update({channel}, 2.0);
    requireNear(computed.values()[0].value, 20.0, 1e-12,
                "average accumulation mismatch");
    requireNear(computed.values()[1].value, 50.0 / 3600.0, 1e-12,
                "integral accumulation mismatch");
    const auto finalized = computed.finalize();
    require(finalized.size() == 2 && finalized[0].sampleCount == 3 &&
                finalized[1].sampleCount == 3,
            "finalize lost computed sample counts");
    requireNear(finalized[0].value, 20.0, 1e-12,
                "final average mismatch");
    requireNear(finalized[1].value, 50.0 / 3600.0, 1e-12,
                "final integral mismatch");
    require(computed.values()[0].sampleCount == 0 &&
                !computed.values()[0].valid,
            "finalize did not start a clean accumulation period");

    asodu::ComputedDefinition throttled;
    throttled.reportCode = "R-T";
    throttled.baseTagCode = "F";
    throttled.mode = asodu::ComputedMode::Average;
    throttled.countMax = 1;
    computed.setDefinitions({throttled});
    computed.update({channel}, 0.0);
    require(computed.values()[0].sampleCount == 0,
            "countMax=1 did not skip the first legacy call");
    computed.update({channel}, 1.0);
    require(computed.values()[0].sampleCount == 1,
            "countMax=1 did not process on the threshold call");
    computed.update({channel}, 2.0);
    require(computed.values()[0].sampleCount == 1,
            "countMax=1 did not alternate skip/process calls");
    throttled.countMax = 2;
    computed.setDefinitions({throttled});
    computed.update({channel}, 0.0);
    computed.update({channel}, 1.0);
    require(computed.values()[0].sampleCount == 0,
            "countMax=2 processed too early");
    computed.update({channel}, 2.0);
    require(computed.values()[0].sampleCount == 1,
            "countMax=2 did not process on the threshold call");
    throttled.countMax = 0;
    computed.setDefinitions({throttled});
    channel.alarms.processingValid = false;
    computed.update({channel}, 3.0);
    require(!computed.values()[0].valid,
            "invalid base sample was included in a computed value");
}

void testShiftReports() {
    asodu::ShiftSchedule schedule;
    schedule.setSlots({{600, 660}, {1320, 60}, {120, 120}});
    schedule.setRetentionDays(60);
    require(schedule.retentionDays() == 60, "retention setting mismatch");
    auto id = schedule.at(testEpoch(1995, 3, 1, 10, 30));
    require(id && id->shift == 1 && id->year == 1995 && id->month == 3 &&
                id->day == 1,
            "normal shift interval mismatch");
    id = schedule.at(testEpoch(1995, 3, 1, 22, 30));
    require(id && id->shift == 2 && id->day == 1,
            "overnight shift start mismatch");
    id = schedule.at(testEpoch(1995, 3, 2, 0, 30));
    require(id && id->shift == 2 && id->day == 1,
            "overnight shift did not retain the previous report date");
    require(!schedule.at(testEpoch(1995, 3, 2, 1, 0)).has_value(),
            "overnight shift end was inclusive instead of exclusive");
    require(!schedule.at(testEpoch(1995, 3, 1, 12, 0)).has_value(),
            "start == end should mean no shift");

    asodu::ShiftSchedule demoSchedule;
    demoSchedule.setSlots({{910, 915}, {915, 920}, {920, 925},
                           {925, 930}, {930, 935}});
    asodu::ComputedDefinition definition;
    definition.reportCode = "R-101";
    definition.baseTagCode = "F";
    definition.mode = asodu::ComputedMode::Average;
    definition.countMax = 0;
    asodu::ShiftReportService service;
    service.configure(demoSchedule, {definition});
    service.setClock(testEpoch(1995, 3, 1, 15, 8), 60.0);
    auto channel = testChannel("F", 10.0);
    require(service.update({channel}, 0.0).empty(),
            "pre-shift sample produced a report");
    require(service.update({channel}, 2.0).empty(),
            "shift entry produced a premature report");
    channel.value = 20.0;
    auto finished = service.update({channel}, 7.0);
    require(finished.size() == 1 && finished[0].shift.shift == 1 &&
                finished[0].sampleCount == 1,
            "shift transition did not finalize exactly one report");
    requireNear(finished[0].value, 10.0, 1e-12,
                "shift report average mismatch");
    require(finished[0].periodStart == testEpoch(1995, 3, 1, 15, 10) &&
                finished[0].periodEnd == testEpoch(1995, 3, 1, 15, 15),
            "shift report period boundaries mismatch");
    finished = service.update({channel}, 12.0);
    require(finished.size() == 1 && finished[0].shift.shift == 2 &&
                service.completedReports().size() == 2 &&
                service.currentShift() && service.currentShift()->shift == 3,
            "successive shift finalization mismatch");
    require(service.currentShiftLabel().find("shift 3") != std::string::npos,
            "shift label was not updated");

    asodu::ShiftSchedule overnight;
    overnight.setSlots({{1320, 60}});
    asodu::ComputedDefinition everySample = definition;
    everySample.countMax = 0;
    asodu::ShiftReportService overnightService;
    overnightService.configure(overnight, {everySample});
    overnightService.setClock(testEpoch(1995, 3, 1, 22, 0), 60.0);
    channel = testChannel("F", 10.0);
    overnightService.update({channel}, 0.0);
    finished = overnightService.update({channel}, 180.0);
    require(finished.size() == 1 && finished[0].shift.day == 1 &&
                finished[0].periodEnd == testEpoch(1995, 3, 2, 1, 0),
            "overnight report date rollover mismatch");
}

void testProcessingRepositories(const fs::path& temp) {
    const fs::path path = temp / "processing.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), path,
                  fs::copy_options::overwrite_existing);
    asodu::Database database(path.string());
    std::string error;
    require(database.open(error) && database.ensureRuntimeSchema(error), error);
    asodu::ProcessingRepository processingRepository(database);
    std::vector<asodu::ProcessingProfile> profiles;
    require(processingRepository.loadProfiles(profiles, error), error);
    require(profiles.size() == 6, "canonical G8 profile count mismatch");
    const auto t = std::find_if(profiles.begin(), profiles.end(),
                                [](const auto& profile) {
                                    return profile.tagCode == "T-101";
                                });
    require(t != profiles.end() && t->legacyKey == "01040001" &&
                t->scaling.hbk == 0.0 && t->scaling.bke == 100.0 &&
                t->activeSetpoints.regulationLow == 60.0 &&
                t->activeSetpoints.regulationHigh == 85.0 &&
                !t->legacySetpoints.validityHigh,
            "T-101 G8/active/legacy setpoint mapping mismatch");
    const auto l = std::find_if(profiles.begin(), profiles.end(),
                                [](const auto& profile) {
                                    return profile.tagCode == "L-101";
                                });
    require(l != profiles.end() && l->legacySetpoints.validityHigh &&
                *l->legacySetpoints.validityHigh == 9.0 &&
                l->activeSetpoints.regulationHigh == 80.0,
            "legacy L-101 bound was silently activated or lost");

    std::vector<asodu::ComputedDefinition> definitions;
    require(processingRepository.loadComputedDefinitions(definitions, error), error);
    require(definitions.size() == 5, "canonical G10 definition count mismatch");
    const auto r105 = std::find_if(definitions.begin(), definitions.end(),
                                   [](const auto& definition) {
                                       return definition.reportCode == "R-105";
                                   });
    require(r105 != definitions.end() && r105->baseTagCode == "X-101" &&
                r105->mode == asodu::ComputedMode::Average &&
                r105->legacyFlags == 244 && r105->countMax == 1,
            "R-105 G10 mapping mismatch");
    asodu::ShiftSchedule schedule;
    std::int64_t baseEpoch = 0;
    double clockScale = 0.0;
    require(processingRepository.loadShiftConfiguration(
                schedule, baseEpoch, clockScale, error),
            error);
    require(schedule.slots().size() == 5 && schedule.retentionDays() == 60 &&
                baseEpoch == testEpoch(1995, 3, 1, 15, 8) && clockScale == 60.0,
            "G1 native shift configuration mismatch");

    asodu::ProcessingEngine engine;
    engine.setProfiles(profiles);
    std::vector<asodu::Channel> channels{testChannel("T-101", 0.56)};
    channels[0].rawValue = 0.56;
    engine.process(channels, 1.0);
    require(processingRepository.saveSamples(channels, 1.0, 100.25, error), error);
    require(queryInt(database, "SELECT COUNT(*) FROM processing_samples") == 1,
            "processing sample was not persisted");
    std::vector<asodu::Channel> unknown{testChannel("NO-SUCH-TAG", 1.0)};
    require(!processingRepository.saveSamples(unknown, 2.0, 101.0, error),
            "foreign-key violation was not reported");
    require(queryInt(database, "SELECT COUNT(*) FROM processing_samples") == 1,
            "failed sample transaction was not rolled back");

    asodu::ShiftReportRepository reportRepository(database);
    std::vector<asodu::ShiftReport> reports;
    require(reportRepository.loadReports(1000, reports, error), error);
    require(reports.size() == 52, "historical C6 report import mismatch");
    require(std::all_of(reports.begin(), reports.end(),
                        [](const auto& report) {
                            return report.shift.year == 1995 &&
                                   report.sampleCount == 0;
                        }),
            "C6 full-year/unknown-count conversion mismatch");
    asodu::ShiftReport report;
    report.reportCode = "R-101";
    report.legacyKey = "01040021";
    report.shift.year = 1995;
    report.shift.month = 1;
    report.shift.day = 1;
    report.shift.shift = 1;
    report.shift.startMinute = 910;
    report.shift.endMinute = 915;
    report.shift.epochSeconds = testEpoch(1995, 1, 1, 15, 10);
    report.value = 12.5;
    report.sampleCount = 7;
    report.periodStart = report.shift.epochSeconds;
    report.periodEnd = testEpoch(1995, 1, 1, 15, 15);
    require(reportRepository.saveReports({report}, error), error);
    require(reportRepository.loadReports(1000, reports, error) && reports.size() == 53,
            "shift report insert mismatch");
    report.value = 13.5;
    require(reportRepository.saveReports({report}, error), error);
    require(reportRepository.loadReports(1000, reports, error) && reports.size() == 53,
            "shift report upsert created a duplicate");
    const auto saved = std::find_if(reports.begin(), reports.end(),
                                    [](const auto& item) {
                                        return item.shift.year == 1995 &&
                                               item.shift.month == 1 &&
                                               item.shift.day == 1;
                                    });
    require(saved != reports.end() && saved->value == 13.5 &&
                saved->sampleCount == 7,
            "shift report upsert did not replace values");
    std::size_t pruned = 99;
    require(reportRepository.pruneReports(report.periodEnd, pruned, error) &&
                pruned == 0,
            "retention removed a report at the exact cutoff");
    require(reportRepository.pruneReports(report.periodEnd + 1, pruned, error) &&
                pruned == 1,
            "retention did not prune the expired report");
    require(reportRepository.loadReports(1000, reports, error) && reports.size() == 52,
            "retention changed unrelated historical reports");
    database.close();
    fs::remove(path);
}

void testDemoRuntime(const fs::path& temp) {
    const fs::path path = temp / "demo-runtime.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), path,
                  fs::copy_options::overwrite_existing);
    asodu::Database database(path.string());
    std::string error;
    require(database.open(error) && database.ensureRuntimeSchema(error), error);
    asodu::DemoRuntime demo(database);
    require(demo.initialize(error), error);
    require(demo.channels().size() == 9, "demo runtime channel count mismatch");
    require(demo.advance(0.0, error), error);
    requireNear(demo.channels()[0].value,
                100.0 * std::sqrt(demo.channels()[0].rawValue), 1e-9,
                "shared runtime did not apply G8 scaling");
    auto snapshot = demo.snapshot();
    require(snapshot.rows.size() == 9 && snapshot.computed.size() == 5,
            "processing snapshot is incomplete");
    require(demo.persist(0.0, error), error);
    require(queryInt(database, "SELECT COUNT(*) FROM processing_samples") == 9,
            "shared runtime did not persist every channel sample");
    const auto initialComputedCount = snapshot.computed[0].sampleCount;
    require(demo.advance(0.1, error), error);
    require(demo.snapshot().computed[0].sampleCount == initialComputedCount,
            "an intermediate SDL frame changed G10 accumulation without a tick");

    for (const double time : {0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 7.0}) {
        require(demo.advance(time, error), error);
    }
    require(demo.persist(7.0, error), error);
    snapshot = demo.snapshot();
    require(snapshot.shiftLabel.find("shift 2") != std::string::npos,
            "shared runtime did not advance the demo shift clock");
    const auto newReports = std::count_if(
        snapshot.completedReports.begin(), snapshot.completedReports.end(),
        [](const auto& report) {
            return report.periodStart == testEpoch(1995, 3, 1, 15, 10) &&
                   report.sampleCount > 0;
        });
    require(newReports == 5, "shared runtime did not finalize all five G10 reports");
    require(snapshot.completedReports.size() >= 5 &&
                std::all_of(snapshot.completedReports.begin(),
                            snapshot.completedReports.begin() + 5,
                            [](const auto& report) {
                                return report.sampleCount > 0;
                            }),
            "measured reports were hidden behind imported C6 history");
    const std::string reportQuery =
        "SELECT COUNT(*) FROM shift_reports WHERE period_start=" +
        std::to_string(testEpoch(1995, 3, 1, 15, 10)) +
        " AND sample_count>0";
    require(queryInt(database, reportQuery.c_str()) == 5,
            "finalized reports were not persisted with sample counts");
    require(queryInt(database, "SELECT COUNT(*) FROM processing_samples") == 18,
            "shared runtime persist cadence mismatch");
    require(queryInt(database, "SELECT COUNT(*) FROM archive_values") == 1212,
            "shared runtime analog archive count mismatch");
    database.close();
    fs::remove(path);
}

void testTransactionAtomicity(const fs::path& temp) {
    const fs::path schemaPath = temp / "schema-rollback.db";
    {
        asodu::Database database(schemaPath.string());
        std::string error;
        require(database.open(error), error);
        require(asodu::sql::exec(database.handle(), R"SQL(
            PRAGMA user_version = 2;
            CREATE TABLE tags (
                code TEXT PRIMARY KEY,
                name TEXT NOT NULL,
                legacy_key TEXT,
                low_limit REAL NOT NULL,
                high_limit REAL NOT NULL,
                discrete INTEGER NOT NULL DEFAULT 0,
                alarm_when_on INTEGER NOT NULL DEFAULT 0,
                map_source TEXT NOT NULL DEFAULT 'demo'
            );
            INSERT INTO tags VALUES ('OLD','Preserved tag',NULL,0,1,0,0,'demo');
            CREATE TABLE shift_reports(dummy INTEGER);
        )SQL", error), error);
        require(!database.ensureRuntimeSchema(error),
                "incompatible late schema object was accepted");
        require(queryInt(database, "PRAGMA user_version") == 2 &&
                    queryInt(database, "SELECT COUNT(*) FROM tags") == 1 &&
                    queryInt(database, "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='processing_profiles'") == 0,
                "failed schema creation left partial DDL behind");
    }
    fs::remove(schemaPath);

    const fs::path initializePath = temp / "initialize-rollback.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), initializePath,
                  fs::copy_options::overwrite_existing);
    {
        asodu::Database database(initializePath.string());
        std::string error;
        require(database.open(error) && database.ensureRuntimeSchema(error), error);
        require(asodu::sql::exec(database.handle(), R"SQL(
            DELETE FROM tags WHERE code='M-101';
            UPDATE shift_reports SET sample_count=-1;
        )SQL", error), error);
        asodu::DemoRuntime demo(database);
        require(!demo.initialize(error),
                "invalid persisted reports did not reject initialization");
        require(queryInt(database, "SELECT COUNT(*) FROM tags WHERE code='M-101'") == 0,
                "failed initialization left seeded tags behind");
    }
    fs::remove(initializePath);

    const fs::path persistPath = temp / "persist-rollback.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), persistPath,
                  fs::copy_options::overwrite_existing);
    {
        asodu::Database database(persistPath.string());
        std::string error;
        require(database.open(error) && database.ensureRuntimeSchema(error), error);
        asodu::DemoRuntime demo(database);
        require(demo.initialize(error), error);
        for (const double time : {0.0, 0.1, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 7.0}) {
            require(demo.advance(time, error), error);
        }
        require(asodu::sql::exec(database.handle(), R"SQL(
            CREATE TRIGGER reject_report_insert BEFORE INSERT ON shift_reports
            BEGIN SELECT RAISE(ABORT,'injected report insert failure'); END;
            CREATE TRIGGER reject_report_update BEFORE UPDATE ON shift_reports
            BEGIN SELECT RAISE(ABORT,'injected report update failure'); END;
        )SQL", error), error);
        require(!demo.persist(7.0, error),
                "injected report failure did not fail the persist unit");
        require(queryInt(database, "SELECT COUNT(*) FROM processing_samples") == 0 &&
                    queryInt(database, "SELECT COUNT(*) FROM archive_values") == 1200 &&
                    queryInt(database, "SELECT COUNT(*) FROM shift_reports WHERE sample_count>0") == 0,
                "failed persist committed an earlier repository write");
        const auto pending = demo.snapshot().completedReports;
        require(std::count_if(pending.begin(), pending.end(), [](const auto& report) {
                    return report.sampleCount > 0;
                }) == 5,
                "failed persist discarded retryable pending reports");
        require(asodu::sql::exec(database.handle(), R"SQL(
            DROP TRIGGER reject_report_insert;
            DROP TRIGGER reject_report_update;
        )SQL", error), error);
        require(demo.persist(7.0, error), error);
        require(queryInt(database, "SELECT COUNT(*) FROM processing_samples") == 9 &&
                    queryInt(database, "SELECT COUNT(*) FROM archive_values") == 1206 &&
                    queryInt(database, "SELECT COUNT(*) FROM shift_reports WHERE sample_count>0") == 5,
                "retry did not commit one complete persist unit");
        const auto committed = demo.snapshot().completedReports;
        require(std::count_if(committed.begin(), committed.end(), [](const auto& report) {
                    return report.sampleCount > 0;
                }) == 5,
                "successful retry duplicated pending reports");
    }
    fs::remove(persistPath);
}

void testGuiBackendFfi(const fs::path& temp) {
    const fs::path path = temp / "gui-backend.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), path,
                  fs::copy_options::overwrite_existing);
    char error[512] = {};
    AsoduDemo* demo = asodu_demo_create(path.string().c_str(), error, sizeof error);
    require(demo != nullptr, error);
    AsoduFfiSnapshot snapshot{};
    require(asodu_demo_snapshot(demo, &snapshot) == 1, "FFI snapshot failed");
    require(snapshot.channel_count == 9 && snapshot.computed_count == 5 &&
                snapshot.report_count == 52,
            "FFI snapshot counts mismatch or report history was truncated");
    require(snapshot.channels[0].low_limit_set &&
                snapshot.channels[0].high_limit_set,
            "FFI lost active limit presence");
    require(asodu_demo_advance(demo, 0.0, error, sizeof error) == 1, error);
    require(asodu_demo_snapshot(demo, &snapshot) == 1, "FFI snapshot failed");
    requireNear(snapshot.channels[0].value,
                100.0 * std::sqrt(snapshot.channels[0].raw_value), 1e-9,
                "FFI exposed an unscaled raw value");
    require(asodu_demo_persist(demo, 0.0, error, sizeof error) == 1, error);
    for (const double time : {2.0, 3.0, 7.0})
        require(asodu_demo_advance(demo, time, error, sizeof error) == 1, error);
    require(asodu_demo_persist(demo, 7.0, error, sizeof error) == 1, error);
    require(asodu_demo_snapshot(demo, &snapshot) == 1, "FFI snapshot failed");
    require(std::any_of(snapshot.reports,
                        snapshot.reports + snapshot.report_count,
                        [](const auto& report) {
                            return report.sample_count > 0 && report.shift == 1;
                        }),
            "FFI did not expose finalized shift reports");
    AsoduFfiMapping mapping{};
    require(asodu_demo_load_indicators(demo, 0, "mel_01.json", 572, 414,
                                       &mapping, error, sizeof error) == 1,
            error);
    require(mapping.mapped_count == 8 && mapping.unmapped_count == 0 &&
                mapping.count == 8 && mapping.items[0].kind == 0 &&
                mapping.items[0].x == 68 && mapping.items[0].y == 233 &&
                mapping.items[0].w == 8 && mapping.items[0].h == 95,
            "FFI G11 mapping/coordinate mismatch");
    require(asodu_demo_load_indicators(
                demo, std::numeric_limits<int>::max(), "mel_01.json", 572, 414,
                &mapping, error, sizeof error) == 0,
            "FFI accepted an overflowing slide index");
    asodu_demo_destroy(demo);
    require(asodu_demo_snapshot(nullptr, &snapshot) == 0,
            "FFI accepted a null demo handle");
    fs::remove(path);
}

void testLayoutStore(const fs::path& temp) {
    const fs::path path = temp / "window-layout";
    const asodu::LayoutStore store(path.string());
    const std::vector<asodu::WindowLayoutEntry> expected{
        {"trend", 2, 1, 2, 30, 12, false},
        {"mimic", 1, 4, 5, 60, 30, true},
    };
    require(store.save(expected), "cannot save layout fixture");
    require(!fs::exists(path.string() + ".tmp"), "layout temporary file was not cleaned");
    require(store.save(expected), "cannot replace an existing layout atomically");
    const auto loaded = store.load();
    require(loaded.size() == expected.size(), "layout round-trip count mismatch");
    require(loaded[0].kind == "trend" && loaded[0].index == 2 &&
                loaded[0].x0 == 1 && loaded[0].y1 == 12 && !loaded[0].visible &&
                loaded[1].kind == "mimic" && loaded[1].visible,
            "layout round-trip values mismatch");
    {
        std::ofstream output(path, std::ios::app);
        output << "malformed row\n";
        output << "trend 0 1 2 3 4 1 extra\n";
    }
    require(store.load().size() == expected.size(), "malformed layout rows were accepted");
}

void testErrorBoundaries(const fs::path& temp) {
    asodu::Database unopened((temp / "unopened.db").string());
    asodu::RuntimeRepository runtime(unopened);
    std::vector<double> values;
    std::string error;
    require(!runtime.loadArchive("T-101", 10, values, error) &&
                error.find("not open") != std::string::npos,
            "repository accepted an unopened database");

    asodu::TelemetryEmulator emulator;
    bool nonFiniteRejected = false;
    try {
        emulator.update(std::numeric_limits<double>::quiet_NaN());
    } catch (const std::invalid_argument&) {
        nonFiniteRejected = true;
    }
    require(nonFiniteRejected, "non-finite simulation time was accepted");
}

void testSchemaVersion(const fs::path& temp) {
    const fs::path oldPath = temp / "old-schema.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), oldPath,
                  fs::copy_options::overwrite_existing);
    {
        asodu::Database database(oldPath.string());
        std::string error;
        require(database.open(error), error);
        require(asodu::sql::exec(database.handle(), "PRAGMA user_version = 1", error), error);
        require(!database.ensureRuntimeSchema(error),
                "schema version 1 was accepted without migration");
        require(error.find("unsupported SQLite schema version") != std::string::npos,
                "schema version error is not actionable");
    }
    fs::remove(oldPath);

    const fs::path freshPath = temp / "fresh-schema.db";
    {
        asodu::Database database(freshPath.string());
        std::string error;
        require(database.open(error) && database.ensureRuntimeSchema(error), error);
        asodu::sql::Statement statement;
        require(asodu::sql::prepare(database.handle(), "PRAGMA user_version", statement, error), error);
        require(sqlite3_step(statement.value) == SQLITE_ROW &&
                    sqlite3_column_int(statement.value, 0) == 3,
                "fresh database did not receive schema version 3");
    }
    fs::remove(freshPath);

    const fs::path additivePath = temp / "additive-v2.db";
    {
        asodu::Database database(additivePath.string());
        std::string error;
        require(database.open(error), error);
        require(asodu::sql::exec(database.handle(), R"SQL(
            PRAGMA user_version = 2;
            CREATE TABLE tags (
                code TEXT PRIMARY KEY,
                name TEXT NOT NULL,
                legacy_key TEXT,
                low_limit REAL NOT NULL,
                high_limit REAL NOT NULL,
                discrete INTEGER NOT NULL DEFAULT 0,
                alarm_when_on INTEGER NOT NULL DEFAULT 0,
                map_source TEXT NOT NULL DEFAULT 'demo'
            );
            INSERT INTO tags VALUES ('OLD','Preserved tag',NULL,0,1,0,0,'demo');
        )SQL", error), error);
        require(database.ensureRuntimeSchema(error), error);
        require(queryInt(database, "PRAGMA user_version") == 3 &&
                    queryInt(database, "SELECT COUNT(*) FROM tags") == 1 &&
                    queryInt(database, "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='processing_profiles'") == 1,
                "additive v2-to-v3 migration did not preserve data/create processing tables");
    }
    fs::remove(additivePath);
}

void testRepositories(const fs::path& temp) {
    const fs::path databasePath = temp / "runtime.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), databasePath,
                  fs::copy_options::overwrite_existing);
    {
        asodu::Database database(databasePath.string());
        std::string error;
        require(database.open(error) && database.ensureRuntimeSchema(error), error);
        asodu::RuntimeRepository runtime(database);
        asodu::LegacyRepository legacy(database);
        asodu::TelemetryEmulator emulator;
        require(emulator.channels().size() == 9, "unexpected emulator channel count");
        require(runtime.seedDemoTags(emulator.channels(), error), error);
        asodu::ProcessingRepository processingRepository(database);
        std::vector<asodu::ProcessingProfile> profiles;
        require(processingRepository.loadProfiles(profiles, error), error);
        asodu::ProcessingEngine processing;
        processing.setProfiles(profiles);

        const auto slideCode = legacy.slideCodeForFile("/tmp/MEL_01.sld", error);
        require(slideCode && *slideCode == 8, "slide basename normalization failed");
        std::vector<asodu::MimicElement> elements;
        require(legacy.loadMimicElements(*slideCode, elements, error), error);
        require(elements.size() == 8, "unexpected G11 element count");
        asodu::MimicIndicators indicators;
        require(asodu::mapLegacyMimicElements(
                    elements, emulator.channels(), legacy, 572, 414, indicators, error),
                error);
        require(indicators.mappedElements == 8 && indicators.unmappedElements == 0 &&
                    indicators.invalidElements == 0 && indicators.bars.size() == 8,
                "unexpected G11 mapping result");
        require(indicators.bars[0].x == 68 && indicators.bars[0].y == 233 &&
                    indicators.bars[0].w == 8 && indicators.bars[0].h == 95,
                "BGI Y-down to slide Y-up transform is incorrect");

        std::vector<double> before;
        require(runtime.loadArchive("T-101", 100000, before, error), error);
        emulator.update(1.0);
        processing.process(emulator.channels(), 1.0);
        requireNear(emulator.channels()[0].value,
                    100.0 * std::sqrt(emulator.channels()[0].rawValue), 1e-9,
                    "emulator raw counts were not scaled by the T-101 G8 profile");
        require(emulator.channels()[5].code == "X-101" &&
                    emulator.channels()[6].discrete,
                "X-101/discrete channel order mismatch");
        require(runtime.saveChannels(emulator.channels(), 1.0, error), error);
        std::vector<double> after;
        require(runtime.loadArchive("T-101", 100000, after, error), error);
        require(after.size() == before.size() + 1, "analog archive sample was not saved");
    }
    fs::remove(databasePath);
}

} // namespace

int main() {
    const fs::path temp = temporaryDirectory();
    try {
        fs::remove_all(temp);
        fs::create_directories(temp);
        testChannelValidation();
        testEmulatorDynamics(temp);
        testScalingAndSetpoints();
        testComputedValues();
        testShiftReports();
        testProcessingRepositories(temp);
        testDemoRuntime(temp);
        testTransactionAtomicity(temp);
        testGuiBackendFfi(temp);
        testSlides(temp);
        testLayoutStore(temp);
        testErrorBoundaries(temp);
        testSchemaVersion(temp);
        testRepositories(temp);
        fs::remove_all(temp);
        std::cout << "asodu core tests: OK\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "asodu core tests: " << error.what() << '\n';
        fs::remove_all(temp);
        return 1;
    }
}
