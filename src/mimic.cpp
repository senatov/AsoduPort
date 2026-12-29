#include "mimic.h"

#include <cstdio>
#include <string>
#include <utility>

#include "braille.h"

namespace asodu {

TMimicView::TMimicView(const TRect& bounds, const Slide* slide,
                       const std::vector<Channel>* channels,
                       std::vector<LampDef> lamps, std::vector<BarDef> bars)
    : TView(bounds), slide_(slide), channels_(channels),
      lamps_(std::move(lamps)), bars_(std::move(bars)) {}

void TMimicView::draw() {
    TColorAttr color = getColor(1);
    short w = size.x, h = size.y;
    if (w <= 0 || h <= 0)
        return;

    char head[192];
    if (slide_ && slide_->width() > 0)
        std::snprintf(head, sizeof head, " %s — animated mimic (lamps + bars)",
                      slide_->name().c_str());
    else
        std::snprintf(head, sizeof head, " Mimic: slide not loaded");

    TDrawBuffer buf;
    buf.moveChar(0, ' ', color, (ushort)w);
    buf.moveStr(0, head, color);
    writeLine(0, 0, w, 1, buf);
    if (h <= 1)
        return;

    BrailleCanvas cv(w, h - 1);
    if (slide_ && slide_->width() > 0 && channels_) {
        const int SW = slide_->width(), SH = slide_->height();
        const int W = cv.width(), H = cv.height();
        auto mx = [&](int x) { return x * W / SW; };
        auto my = [&](int y) { return (SH - y) * H / SH; }; // slide Y up -> dots down

        // Static background: slide vectors and polygon outlines.
        for (const auto& l : slide_->lines())
            cv.line(mx(l.x0), my(l.y0), mx(l.x1), my(l.y1));
        for (const auto& p : slide_->polygons()) {
            for (size_t i = 0; i < p.points.size(); ++i) {
                auto a = p.points[i];
                auto b = p.points[(i + 1) % p.points.size()];
                cv.line(mx(a.first), my(a.second), mx(b.first), my(b.second));
            }
        }

        const bool phase = ((int)(time_ * 2.0)) & 1; // blink toggle per refresh

        // Lamps: filled when ON, outline when OFF, blinking on alarm.
        for (const auto& l : lamps_) {
            if (l.channel < 0 || l.channel >= (int)channels_->size())
                continue;
            const Channel& c = (*channels_)[l.channel];
            const int cx = mx(l.x), cy = my(l.y);
            int r = l.r * W / SW;
            if (r < 2) r = 2;
            const bool on = c.discrete ? c.value > 0.5 : !c.alarm();
            const bool blinkOff = c.alarm() && phase;
            if (on && !blinkOff)
                cv.fillCircle(cx, cy, r);
            else
                cv.circleOutline(cx, cy, r);
        }

        // Bars: fill height follows the analog value between its setpoints.
        for (const auto& b : bars_) {
            if (b.channel < 0 || b.channel >= (int)channels_->size())
                continue;
            const Channel& c = (*channels_)[b.channel];
            double f = (c.value - c.lowLimit) / (c.highLimit - c.lowLimit);
            if (f < 0) f = 0;
            if (f > 1) f = 1;
            const int x0 = mx(b.x), x1 = mx(b.x + b.w);
            const int yBottom = my(b.y), yTop = my(b.y + b.h);
            cv.line(x0, yBottom, x0, yTop);
            cv.line(x1, yBottom, x1, yTop);
            cv.line(x0, yTop, x1, yTop);
            cv.line(x0, yBottom, x1, yBottom);
            const int yFill = yBottom - (int)((yBottom - yTop) * f);
            if (!(c.alarm() && phase))
                cv.fillRect(x0 + 1, yFill, x1 - 1, yBottom - 1);
        }
    }

    for (short cy = 0; cy < h - 1; ++cy) {
        std::string row = cv.row(cy);
        TDrawBuffer line;
        line.moveChar(0, ' ', color, (ushort)w);
        line.moveStr(0, row.c_str(), color);
        writeLine(0, cy + 1, w, 1, line);
    }
}

} // namespace asodu
