#pragma once

#include "database.h"
#include "processing.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace asodu {

// Persistence for finalized shift reports only. Accumulation and transition
// detection stay in ShiftReportService; retention is an explicit DB operation.
class ShiftReportRepository {
public:
    explicit ShiftReportRepository(Database& database) : database_(database) {}

    bool saveReports(const std::vector<ShiftReport>& reports, std::string& error);
    bool loadReports(std::size_t limit, std::vector<ShiftReport>& reports,
                     std::string& error);
    bool pruneReports(std::int64_t cutoffEpochSeconds, std::size_t& pruned,
                      std::string& error);

private:
    Database& database_;
};

} // namespace asodu
