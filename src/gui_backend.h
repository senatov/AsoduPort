#pragma once

#include "database.h"
#include "demo_runtime.h"
#include "legacy_repository.h"
#include "mimic_model.h"
#include "processing.h"

#include <string>

namespace asodu {

// Native composition used by the portable GPUI frontend. It exposes only
// runtime DTOs and mapped indicators; GUI toolkits never own SQLite or domain
// objects directly.
class GuiBackend {
public:
    explicit GuiBackend(const std::string& databasePath);

    bool initialize(std::string& error);
    bool advance(double simulationTime, std::string& error);
    bool persist(double simulationTime, std::string& error);
    ProcessingSnapshot snapshot() const;

    bool loadIndicators(int slideIndex, const std::string& file,
                        int slideWidth, int slideHeight,
                        MimicIndicators& indicators, std::string& error);

private:
    Database database_;
    DemoRuntime demo_;
    LegacyRepository legacy_;
};

} // namespace asodu
