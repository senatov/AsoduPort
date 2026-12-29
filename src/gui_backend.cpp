#include "gui_backend.h"

#include <limits>
#include <utility>

namespace asodu {

GuiBackend::GuiBackend(const std::string& databasePath)
    : database_(databasePath), demo_(database_), legacy_(database_) {}

bool GuiBackend::initialize(std::string& error) {
    if (!database_.open(error) || !database_.ensureRuntimeSchema(error))
        return false;
    return demo_.initialize(error);
}

bool GuiBackend::advance(double simulationTime, std::string& error) {
    return demo_.advance(simulationTime, error);
}

bool GuiBackend::persist(double simulationTime, std::string& error) {
    return demo_.persist(simulationTime, error);
}

ProcessingSnapshot GuiBackend::snapshot() const {
    return demo_.snapshot();
}

bool GuiBackend::loadIndicators(int slideIndex, const std::string& file,
                                int slideWidth, int slideHeight,
                                MimicIndicators& indicators, std::string& error) {
    error.clear();
    if (slideIndex < 0 ||
        slideIndex > std::numeric_limits<int>::max() - 8 ||
        slideWidth <= 0 || slideHeight <= 0) {
        error = "invalid slide index or dimensions";
        return false;
    }
    const auto slideCode = legacy_.slideCodeForFile(file, error);
    if (!slideCode && !error.empty())
        return false;
    const int code = slideCode.value_or(8 + slideIndex);
    std::vector<MimicElement> elements;
    if (!legacy_.loadMimicElements(code, elements, error))
        return false;
    MimicIndicators mapped;
    if (!mapLegacyMimicElements(elements, demo_.channels(), legacy_,
                                slideWidth, slideHeight, mapped, error))
        return false;
    indicators = std::move(mapped);
    return true;
}

} // namespace asodu
