#pragma once

#include "database.h"
#include "processing.h"

#include <cstdint>
#include <string>
#include <vector>

namespace asodu {

// SQLite boundary for editable processing configuration and raw/processed
// samples. Domain objects in processing.h never include SQLite headers.
class ProcessingRepository {
public:
    explicit ProcessingRepository(Database& database) : database_(database) {}

    bool loadProfiles(std::vector<ProcessingProfile>& profiles, std::string& error);
    bool loadComputedDefinitions(
        std::vector<ComputedDefinition>& definitions, std::string& error);
    bool loadShiftConfiguration(ShiftSchedule& schedule,
                                std::int64_t& baseEpochSeconds,
                                double& clockScale, std::string& error);
    bool saveSamples(const std::vector<Channel>& channels,
                     double simulationTime, double sampledAt, std::string& error);

private:
    Database& database_;
};

} // namespace asodu
