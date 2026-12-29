#pragma once

#include <optional>
#include <string>
#include <vector>

#include "database.h"
#include "mimic_model.h"

namespace asodu {

// Read-only persistence boundary for migrated legacy catalog/mimic data.
class LegacyRepository {
public:
    explicit LegacyRepository(Database& database) : database_(database) {}

    std::optional<int> slideCodeForFile(
        const std::string& fileName, std::string& error);
    bool loadMimicElements(
        int slideCode,
        std::vector<MimicElement>& elements,
        std::string& error);
    std::optional<std::string> tagCodeForLegacyKey(
        const std::string& legacyKey, std::string& error);

private:
    Database& database_;
};

} // namespace asodu
