#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "database.h"
#include "emulator.h"

namespace asodu {

// Persistence boundary for native emulator tags, current values and history.
class RuntimeRepository {
public:
    explicit RuntimeRepository(Database& database) : database_(database) {}

    bool seedDemoTags(const std::vector<Channel>& channels, std::string& error);
    bool saveChannels(
        const std::vector<Channel>& channels,
        double simulationTime,
        std::string& error);
    bool loadArchive(
        const std::string& tagCode,
        std::size_t limit,
        std::vector<double>& values,
        std::string& error);

private:
    Database& database_;
};

} // namespace asodu
