#pragma once

#include "database.h"
#include "emulator.h"
#include "processing.h"
#include "processing_repository.h"
#include "runtime_repository.h"
#include "shift_repository.h"

#include <cstdint>
#include <string>
#include <vector>

namespace asodu {

// Composition root shared by every frontend. Acquisition, processing, report
// transitions and persistence happen here exactly once; views consume channel
// and ProcessingSnapshot DTOs.
class DemoRuntime {
public:
    explicit DemoRuntime(Database& database);

    bool initialize(std::string& error);
    bool advance(double simulationTime, std::string& error);
    bool persist(double simulationTime, std::string& error);

    const std::vector<Channel>& channels() const { return emulator_.channels(); }
    const ProcessingEngine& processing() const { return processing_; }
    const ShiftReportService& shifts() const { return shifts_; }
    RuntimeRepository& runtimeRepository() { return runtime_; }
    ProcessingSnapshot snapshot() const;
    std::int64_t demoEpoch(double simulationTime) const;
    bool initialized() const { return initialized_; }

private:
    static bool sameReport(const ShiftReport& left, const ShiftReport& right);
    static void mergeReports(std::vector<ShiftReport>& target,
                             const std::vector<ShiftReport>& source);

    Database& database_;
    RuntimeRepository runtime_;
    ProcessingRepository processingRepository_;
    ShiftReportRepository reportRepository_;
    TelemetryEmulator emulator_;
    ProcessingEngine processing_;
    ShiftReportService shifts_;
    std::int64_t baseEpochSeconds_ = 0;
    double clockScale_ = 60.0;
    bool initialized_ = false;
    double lastShiftUpdate_ = 0.0;
    bool hasShiftUpdate_ = false;
    std::vector<ShiftReport> recentReports_;
    std::vector<ShiftReport> pendingReports_;
};

} // namespace asodu
