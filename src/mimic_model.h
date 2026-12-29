#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "emulator.h"

namespace asodu {

// Typed legacy G11 record. Bytes 2..5 are one tag key, not independent I/O.
struct MimicElement {
    int slideCode = 0;
    std::string tagKey;
    std::string type;
    int x0 = 0;
    int y0 = 0;
    int x2 = 0;
    int y2 = 0;
    int color = 0;
    int rMeaning = 0;
};

struct LampDef {
    int channel = -1;
    int x = 0;
    int y = 0;
    int r = 0;
};

struct BarDef {
    int channel = -1;
    int x = 0;
    int y = 0; // lower-left, in slide units
    int w = 0;
    int h = 0;
};

struct MimicIndicators {
    std::vector<LampDef> lamps;
    std::vector<BarDef> bars;
    std::size_t mappedElements = 0;
    std::size_t unmappedElements = 0;
    std::size_t invalidElements = 0;
};

class LegacyRepository;

// Application mapping zone: legacy coordinates/keys -> native channel indicators.
// Returns false for invalid dimensions or a persistence error; unmapped legacy
// keys are counted and skipped rather than presented as acquired I/O channels.
bool mapLegacyMimicElements(
    const std::vector<MimicElement>& elements,
    const std::vector<Channel>& channels,
    LegacyRepository& repository,
    int slideWidth,
    int slideHeight,
    MimicIndicators& output,
    std::string& error);

} // namespace asodu
