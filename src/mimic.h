#pragma once

#define Uses_TView
#include <tvision/tv.h>

#include <string>
#include <vector>

#include "emulator.h"
#include "mimic_coordinates.h"
#include "mimic_model.h"
#include "slide.h"

namespace asodu {

// Mimic diagram view: static vector background plus animated lamps and bars,
// drawn as braille dots. Indicator geometry is supplied by mimic_model.cpp.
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
