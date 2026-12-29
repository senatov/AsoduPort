#pragma once

#include "SDL.h"

#include <vector>

#include "../emulator.h"
#include "../mimic_model.h"
#include "../slide.h"

namespace asodu::gui {

// Pure frame rendering boundary. The caller owns SDL, timing, persistence,
// slide loading, and the decision to present/capture the frame.
void renderMimicFrame(
    SDL_Renderer* renderer,
    int width,
    int height,
    const Slide& slide,
    const MimicIndicators& indicators,
    const std::vector<Channel>& channels,
    double time);

} // namespace asodu::gui
