#include "mimic_model.h"

#include "legacy_repository.h"
#include "mimic_coordinates.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

namespace asodu {
namespace {

int scaleCoordinate(int value, int sourceSize, int targetSize) {
    const long long scaled = static_cast<long long>(value) * targetSize / sourceSize;
    const long long bounded = std::max<long long>(
        std::numeric_limits<int>::min(),
        std::min<long long>(std::numeric_limits<int>::max(), scaled));
    return static_cast<int>(bounded);
}

int channelForCode(const std::string& code, const std::vector<Channel>& channels) {
    for (std::size_t i = 0; i < channels.size(); ++i)
        if (channels[i].code == code)
            return static_cast<int>(i);
    return -1;
}

} // namespace

bool mapLegacyMimicElements(
    const std::vector<MimicElement>& elements,
    const std::vector<Channel>& channels,
    LegacyRepository& repository,
    int slideWidth,
    int slideHeight,
    MimicIndicators& output,
    std::string& error) {
    error.clear();
    if (slideWidth <= 0 || slideHeight <= 0) {
        error = "slide dimensions must be positive";
        return false;
    }

    MimicIndicators mapped;
    for (const MimicElement& element : elements) {
        std::string mappingError;
        const std::optional<std::string> code =
            repository.tagCodeForLegacyKey(element.tagKey, mappingError);
        if (!mappingError.empty()) {
            error = mappingError;
            return false;
        }
        const int channel = code ? channelForCode(*code, channels) : -1;
        if (channel < 0) {
            ++mapped.unmappedElements;
            continue;
        }

        const int x0 = scaleCoordinate(
            std::min(element.x0, element.x2), kLegacyScreenWidth, slideWidth);
        const int x1 = scaleCoordinate(
            std::max(element.x0, element.x2), kLegacyScreenWidth, slideWidth);
        // G11 Y grows down in BGI screen space, while slide Y grows up.
        // Convert before constructing a lower-left-based BarDef/LampDef.
        const int bgiY0 = scaleCoordinate(
            element.y0, kLegacyScreenHeight, slideHeight);
        const int bgiY1 = scaleCoordinate(
            element.y2, kLegacyScreenHeight, slideHeight);
        const int y0 = slideHeight - std::max(bgiY0, bgiY1);
        const int y1 = slideHeight - std::min(bgiY0, bgiY1);
        const bool analog = element.type == "a" || element.type == "A";
        if (analog) {
            if (x1 <= x0 || y1 <= y0) {
                ++mapped.invalidElements;
                continue;
            }
            mapped.bars.push_back({channel, x0, y0, x1 - x0, y1 - y0});
        } else {
            const int radius = std::max(2, std::min(x1 - x0, y1 - y0) / 2);
            mapped.lamps.push_back({channel, (x0 + x1) / 2, (y0 + y1) / 2, radius});
        }
        ++mapped.mappedElements;
    }

    output = std::move(mapped);
    return true;
}

} // namespace asodu
