#pragma once

#define Uses_TView
#include <tvision/tv.h>

#include <string>
#include <vector>

#include "emulator.h"
#include "sld.h"

namespace asodu {

// Animated indicator bound to a tag. Positions are a demo layout;
// the real ones come from the VS01G11 mimic data sheets
// (see docs/data-model.md and legacy/data/g11.btr).
struct LampDef { int channel; int x, y, r; };
struct BarDef { int channel; int x, y, w, h; }; // x,y = lower-left, slide units

// Mimic diagram view: static AutoCAD SLD background plus animated
// lamps (discrete tags) and bar charts (analog tags), drawn as braille dots.
class TMimicView : public TView {
public:
    TMimicView(const TRect& bounds, const Slide* slide,
               const std::vector<Channel>* channels,
               std::vector<LampDef> lamps, std::vector<BarDef> bars);

    void setTime(double t) { time_ = t; }
    void reload() { drawView(); }

    virtual void draw();

private:
    const Slide* slide_;
    const std::vector<Channel>* channels_;
    std::vector<LampDef> lamps_;
    std::vector<BarDef> bars_;
    double time_ = 0.0;
};

} // namespace asodu
