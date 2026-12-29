#pragma once

#include "channel.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace asodu {

// G8 scaling passport. The names follow the original record so the migration
// can be audited against the exported Btrieve data.
struct ScalingPassport {
    double lbk = 0.0;
    double hbk = 0.0;
    double lbe = 0.0;
    double hbe = 0.0;
    double bkb = 0.0;
    double bkc = 0.0;
    double bkd = 0.0;
    double bke = 0.0;
    double kFtr = 0.0;
};

struct SetpointLimits {
    std::optional<double> validityLow;
    std::optional<double> validityHigh;
    std::optional<double> regulationLow;
    std::optional<double> regulationHigh;
    std::optional<double> rateLow;
    std::optional<double> rateHigh;
};

struct ProcessingProfile {
    std::string tagCode;
    std::string legacyKey;
    ScalingPassport scaling;
    SetpointLimits activeSetpoints;
    SetpointLimits legacySetpoints;
    std::string setpointSource = "demo";
    bool enabled = true;
};

struct ScaledValue {
    double filteredRaw = 0.0;
    double value = 0.0;
    bool hasFilteredValue = false;
    bool valid = false;
    std::string error;
};

class ScalingModel {
public:
    static double filter(double raw, double previousFiltered,
                         bool hasPrevious, double coefficient);
    static ScaledValue scale(double raw, double previousFiltered,
                             bool hasPrevious, const ScalingPassport& passport);
};

class ProcessingEngine {
public:
    void setProfiles(std::vector<ProcessingProfile> profiles);
    const std::map<std::string, ProcessingProfile>& profiles() const {
        return profiles_;
    }
    void reset();

    // simulationTime is expressed in seconds and is used only for rate alarms.
    void process(std::vector<Channel>& channels, double simulationTime);

private:
    struct RateHistory {
        double value = 0.0;
        double time = 0.0;
        bool valid = false;
    };

    std::map<std::string, ProcessingProfile> profiles_;
    std::map<std::string, RateHistory> rateHistory_;
};

enum class ComputedMode { Average, Integral };

// G10 gives averaging precedence when both bits are present.
ComputedMode computedModeFromFlags(unsigned flags);

struct ComputedDefinition {
    std::string reportCode;
    std::string legacyKey;
    std::string baseTagCode;
    unsigned legacyFlags = 0;
    ComputedMode mode = ComputedMode::Average;
    bool enabled = true;
    bool archiveEnabled = false;
    int countMax = 1;
    int archiveMax = 1;
    int archiveDepth = 0;
    std::optional<double> regulationLow;
    std::optional<double> regulationHigh;
};

struct ComputedValue {
    std::string reportCode;
    std::string legacyKey;
    std::string baseTagCode;
    ComputedMode mode = ComputedMode::Average;
    double value = 0.0;
    std::uint64_t sampleCount = 0;
    bool valid = false;
    bool archiveEnabled = false;
    std::string error;
};

class ComputedEngine {
public:
    void setDefinitions(std::vector<ComputedDefinition> definitions);
    const std::vector<ComputedDefinition>& definitions() const {
        return definitions_;
    }
    const std::vector<ComputedValue>& values() const { return values_; }

    void update(const std::vector<Channel>& channels, double simulationTime);
    // Returns the final value of every enabled definition and starts a new
    // accumulation period. Reports with no valid samples are marked invalid.
    std::vector<ComputedValue> finalize();
    void reset();

private:
    struct State {
        ComputedDefinition definition;
        double sum = 0.0;
        double integral = 0.0;
        std::uint64_t count = 0;
        int counter = 0;
        double lastTime = 0.0;
        bool hasLastTime = false;
        bool valid = true;
        std::string error;
    };

    static ComputedValue makeValue(const State& state);
    static void clearAccumulation(State& state);

    std::vector<ComputedDefinition> definitions_;
    std::vector<State> states_;
    std::vector<ComputedValue> values_;
};

struct ShiftSlot {
    int startMinute = 0;
    int endMinute = 0;
};

struct ShiftId {
    int year = 0;
    int month = 0;
    int day = 0;
    int shift = 0;
    int startMinute = 0;
    int endMinute = 0;
    std::int64_t epochSeconds = 0; // UTC start of the shift

    bool operator==(const ShiftId&) const = default;
};

class ShiftSchedule {
public:
    void setSlots(std::vector<ShiftSlot> slots);
    void setRetentionDays(int days);
    int retentionDays() const { return retentionDays_; }
    const std::vector<ShiftSlot>& slots() const { return slots_; }

    // Returns the first matching slot. start == end is deliberately no shift;
    // start > end denotes an overnight interval.
    std::optional<ShiftId> at(std::int64_t epochSeconds) const;

private:
    std::vector<ShiftSlot> slots_;
    int retentionDays_ = 60;
};

struct ShiftReport {
    ShiftId shift;
    std::string reportCode;
    std::string legacyKey;
    double value = 0.0;
    std::uint64_t sampleCount = 0;
    std::int64_t periodStart = 0;
    std::int64_t periodEnd = 0;
};

class ShiftReportService {
public:
    ShiftReportService();

    void configure(ShiftSchedule schedule,
                   std::vector<ComputedDefinition> definitions);
    // The demo clock is deterministic: UTC = base + simulationTime * scale.
    void setClock(std::int64_t baseEpochSeconds, double scale);
    ComputedEngine& computed() { return computed_; }
    const ComputedEngine& computed() const { return computed_; }
    const ShiftSchedule& schedule() const { return schedule_; }
    const std::optional<ShiftId>& currentShift() const { return currentShift_; }
    std::string currentShiftLabel() const;
    const std::vector<ShiftReport>& completedReports() const {
        return completedReports_;
    }

    // Returns only reports completed by this call. The caller persists them;
    // this service deliberately has no database dependency.
    std::vector<ShiftReport> update(const std::vector<Channel>& channels,
                                    double simulationTime);
    void reset();

private:
    ShiftSchedule schedule_;
    ComputedEngine computed_;
    std::int64_t baseEpochSeconds_ = 0;
    double clockScale_ = 60.0;
    std::optional<ShiftId> currentShift_;
    std::vector<ShiftReport> completedReports_;
};

// A read-only DTO for TUI/SDL views. It keeps formatting and SQL out of the
// processing domain and gives both frontends exactly the same values.
struct ProcessingRow {
    std::string code;
    std::string name;
    double rawValue = 0.0;
    double filteredValue = 0.0;
    double value = 0.0;
    double lowLimit = 0.0;
    double highLimit = 0.0;
    bool hasLowLimit = true;
    bool hasHighLimit = true;
    bool discrete = false;
    bool alarm = false;
    AlarmState alarms;
    std::string setpointSource;
};

struct ProcessingSnapshot {
    std::vector<ProcessingRow> rows;
    std::vector<ComputedValue> computed;
    std::string shiftLabel;
    std::vector<ShiftReport> completedReports;
};

ProcessingSnapshot makeProcessingSnapshot(
    const std::vector<Channel>& channels, const ProcessingEngine& processing,
    const ShiftReportService& shifts);

} // namespace asodu
