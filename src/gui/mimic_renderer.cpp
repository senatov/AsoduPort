#include "mimic_renderer.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace asodu::gui {
namespace {

constexpr SDL_Color kPaper{242, 232, 213, 255};      // #F2E8D5
constexpr SDL_Color kPaperPanel{235, 222, 196, 255};
constexpr SDL_Color kInk{70, 55, 40, 255};
constexpr double kPi = 3.14159265358979323846;

// BGI EGA indexes, including the original slide() setpalette() remaps.
SDL_Color bgiColor(int idx) {
    switch (idx) {
        case 0:  return {0, 0, 0, 255};
        case 1:  return {85, 255, 85, 255};
        case 2:  return {0, 170, 0, 255};
        case 3:  return {0, 170, 170, 255};
        case 4:  return {170, 0, 0, 255};
        case 5:  return {170, 0, 170, 255};
        case 6:  return {170, 85, 0, 255};
        case 7:  return {255, 255, 255, 255};
        case 8:  return {170, 170, 170, 255};
        case 9:  return {85, 85, 255, 255};
        case 10: return {85, 255, 85, 255};
        case 11: return {85, 255, 255, 255};
        case 12: return {255, 85, 85, 255};
        case 13: return {255, 85, 255, 255};
        case 14: return {255, 255, 85, 255};
        case 15: return {255, 255, 255, 255};
        default: return {200, 200, 200, 255};
    }
}

SDL_Color slideColor(int idx) {
    // Paper is a modern presentation choice; darken light neutral ink for
    // contrast while retaining the original BGI hues.
    if (idx == 7 || idx == 15)
        return kInk;
    if (idx == 1 || idx == 10)
        return {35, 145, 75, 255};
    if (idx == 8)
        return {125, 115, 100, 255};
    return bgiColor(idx);
}

SDL_Color signalColor(int idx) {
    switch (idx) {
        case 1:  return {210, 45, 40, 255};
        case 2:  return {230, 170, 30, 255};
        case 3:  return {35, 145, 75, 255};
        case 4:  return {40, 110, 170, 255};
        case 8:  return {125, 115, 100, 255};
        case 9:  return {160, 145, 120, 255};
        default: return kInk;
    }
}

void setColor(SDL_Renderer* renderer, SDL_Color color, int alpha = 255) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, alpha);
}

struct View {
    double scale = 1.0;
    double offX = 0.0;
    double offY = 0.0;
    int slideW = 1;
    int slideH = 1;
    int outputH = 1;

    void fit(int width, int height, int sw, int sh) {
        slideW = std::max(1, sw);
        slideH = std::max(1, sh);
        outputH = std::max(1, height);
        const double margin = std::min(
            40.0, std::max(0.0, std::min(width, height) * 0.05));
        const double availableW = std::max(1.0, width - 2.0 * margin);
        const double availableH = std::max(1.0, height - 2.0 * margin);
        scale = std::max(0.0001,
                         std::min(availableW / slideW, availableH / slideH));
        offX = (width - slideW * scale) / 2.0;
        offY = (height - slideH * scale) / 2.0;
    }

    double px(int x) const { return offX + x * scale; }
    double py(int y) const { return offY + (slideH - y) * scale; }
};

void line2(SDL_Renderer* renderer, double x0, double y0, double x1, double y1) {
    SDL_RenderDrawLine(renderer, static_cast<int>(x0), static_cast<int>(y0),
                       static_cast<int>(x1), static_cast<int>(y1));
    SDL_RenderDrawLine(renderer, static_cast<int>(x0) + 1, static_cast<int>(y0) + 1,
                       static_cast<int>(x1) + 1, static_cast<int>(y1) + 1);
}

void fillCircle(SDL_Renderer* renderer, int cx, int cy, int radius) {
    if (radius <= 0)
        return;
    for (int dy = -radius; dy <= radius; ++dy) {
        const int span = static_cast<int>(
            std::sqrt(static_cast<double>(radius * radius - dy * dy)));
        SDL_RenderDrawLine(renderer, cx - span, cy + dy, cx + span, cy + dy);
    }
}

void circleOutline(SDL_Renderer* renderer, int cx, int cy, int radius) {
    if (radius <= 0)
        return;
    for (int i = 0; i < 72; ++i) {
        const double angle = 2.0 * kPi * i / 72.0;
        SDL_RenderDrawPoint(renderer,
                            cx + static_cast<int>(radius * std::cos(angle)),
                            cy + static_cast<int>(radius * std::sin(angle)));
    }
}

void fillPolygon(
    SDL_Renderer* renderer,
    const SlidePolygon& polygon,
    const View& view,
    SDL_Color color) {
    const auto& points = polygon.points;
    if (points.size() < 3)
        return;
    int minY = std::numeric_limits<int>::max();
    int maxY = std::numeric_limits<int>::min();
    for (const auto& point : points) {
        const int y = static_cast<int>(view.py(point.second));
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
    }
    minY = std::max(0, minY);
    maxY = std::min(view.outputH - 1, maxY);
    if (minY > maxY)
        return;

    setColor(renderer, color, 64);
    for (int y = minY; y <= maxY; ++y) {
        std::vector<double> intersections;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto& a = points[i];
            const auto& b = points[(i + 1) % points.size()];
            const double ay = view.py(a.second);
            const double by = view.py(b.second);
            if ((ay <= y && by > y) || (by <= y && ay > y)) {
                const double t = (y - ay) / (by - ay);
                intersections.push_back(
                    view.px(a.first) + t * (view.px(b.first) - view.px(a.first)));
            }
        }
        std::sort(intersections.begin(), intersections.end());
        for (std::size_t i = 0; i + 1 < intersections.size(); i += 2)
            SDL_RenderDrawLine(renderer, static_cast<int>(intersections[i]), y,
                               static_cast<int>(intersections[i + 1]), y);
    }
}

void drawMappedIndicators(
    SDL_Renderer* renderer,
    const MimicIndicators& indicators,
    const View& view,
    const std::vector<Channel>& channels,
    bool phase) {
    for (const BarDef& bar : indicators.bars) {
        if (bar.channel < 0 || bar.channel >= static_cast<int>(channels.size()))
            continue;
        const Channel& channel = channels[bar.channel];
        const double range = channel.highLimit - channel.lowLimit;
        const double fraction = range > 0.0
            ? std::clamp((channel.value - channel.lowLimit) / range, 0.0, 1.0)
            : 0.0;
        const int left = static_cast<int>(view.px(bar.x));
        const int right = static_cast<int>(view.px(bar.x + bar.w));
        const int bottom = static_cast<int>(view.py(bar.y));
        const int top = static_cast<int>(view.py(bar.y + bar.h));
        if (right <= left || bottom <= top)
            continue;
        const SDL_Rect frame{left, top, right - left, bottom - top};
        setColor(renderer, signalColor(9));
        SDL_RenderDrawRect(renderer, &frame);
        const int fillTop = bottom - static_cast<int>((bottom - top) * fraction);
        const SDL_Rect fill{left + 1, fillTop,
                            std::max(0, right - left - 2),
                            std::max(0, bottom - fillTop - 1)};
        setColor(renderer, channel.alarm()
            ? (phase ? signalColor(1) : signalColor(2))
            : signalColor(4));
        SDL_RenderFillRect(renderer, &fill);
    }

    for (const LampDef& lamp : indicators.lamps) {
        if (lamp.channel < 0 || lamp.channel >= static_cast<int>(channels.size()))
            continue;
        const Channel& channel = channels[lamp.channel];
        const int cx = static_cast<int>(view.px(lamp.x));
        const int cy = static_cast<int>(view.py(lamp.y));
        const int radius = std::max(2, static_cast<int>(lamp.r * view.scale));
        const bool on = channel.discrete ? channel.value > 0.5 : !channel.alarm();
        if (channel.alarm()) {
            setColor(renderer, phase ? signalColor(1) : signalColor(2));
            fillCircle(renderer, cx, cy, radius);
        } else if (on) {
            setColor(renderer, signalColor(3));
            fillCircle(renderer, cx, cy, radius);
        } else {
            setColor(renderer, signalColor(8));
            circleOutline(renderer, cx, cy, radius);
        }
    }
}

void drawSidePanel(
    SDL_Renderer* renderer,
    int width,
    int height,
    int slideAreaW,
    const std::vector<Channel>& channels,
    bool phase) {
    const int panelX = slideAreaW + 26;
    const int panelW = width - panelX - 26;
    if (panelW < 80)
        return;

    setColor(renderer, signalColor(8));
    SDL_RenderDrawLine(renderer, slideAreaW + 12, std::min(24, height - 1),
                       slideAreaW + 12, std::max(0, height - 24));

    // Three discrete demo lamps. Compact spacing keeps them inside small windows.
    const int lampSpacing = std::max(32, std::min(76, (panelW - 30) / 3));
    const int lampRadius = std::max(8, std::min(21, lampSpacing / 2 - 4));
    const int lampChannels[3] = {6, 7, 8};
    for (int i = 0; i < 3; ++i) {
        if (lampChannels[i] >= static_cast<int>(channels.size()))
            continue;
        const Channel& channel = channels[lampChannels[i]];
        const int cx = panelX + 42 + i * lampSpacing;
        const int cy = std::min(66, std::max(lampRadius, height / 8));
        const bool on = channel.discrete ? channel.value > 0.5 : !channel.alarm();
        if (channel.alarm()) {
            setColor(renderer, phase ? signalColor(1) : signalColor(2));
            fillCircle(renderer, cx, cy, lampRadius);
        } else if (on) {
            setColor(renderer, signalColor(3));
            fillCircle(renderer, cx, cy, lampRadius);
        } else {
            setColor(renderer, signalColor(8));
            circleOutline(renderer, cx, cy, lampRadius);
        }
    }

    const int baseY = std::max(0, height - 58);
    const int maxH = std::max(1, height - 240);
    const int barW = std::max(4, (panelW - 20) / 6 - 14);
    for (int i = 0; i < 6 && i < static_cast<int>(channels.size()); ++i) {
        const Channel& channel = channels[i];
        const double range = channel.highLimit - channel.lowLimit;
        const double fraction = range > 0.0
            ? std::clamp((channel.value - channel.lowLimit) / range, 0.0, 1.0)
            : 0.0;
        const int x0 = panelX + 14 + i * (barW + 14);
        const int x1 = std::min(width - 1, x0 + barW);
        if (x1 <= x0)
            continue;
        const int yTop = std::max(0, baseY - maxH);
        setColor(renderer, signalColor(9));
        SDL_RenderDrawLine(renderer, x0, baseY, x0, yTop);
        SDL_RenderDrawLine(renderer, x1, baseY, x1, yTop);
        SDL_RenderDrawLine(renderer, x0, yTop, x1, yTop);
        SDL_RenderDrawLine(renderer, x0, baseY, x1, baseY);
        const int yFill = baseY - static_cast<int>(maxH * fraction);
        setColor(renderer, channel.alarm()
            ? (phase ? signalColor(1) : signalColor(2))
            : signalColor(4));
        for (int x = x0 + 2; x <= x1 - 2; ++x)
            SDL_RenderDrawLine(renderer, x, yFill, x, std::max(yFill, baseY - 1));
    }
}

} // namespace

void renderMimicFrame(
    SDL_Renderer* renderer,
    int width,
    int height,
    const Slide& slide,
    const MimicIndicators& indicators,
    const std::vector<Channel>& channels,
    double time) {
    if (!renderer || width <= 0 || height <= 0 || channels.size() < 8 ||
        slide.width() <= 0 || slide.height() <= 0)
        return;

    const int slideAreaW = std::clamp(static_cast<int>(width * 0.70), 1, width);
    View view;
    view.fit(slideAreaW, height, slide.width(), slide.height());
    setColor(renderer, kPaper);
    SDL_RenderClear(renderer);
    const SDL_Rect panelBounds{slideAreaW + 12, 0,
                               std::max(0, width - slideAreaW - 12), height};
    setColor(renderer, kPaperPanel);
    SDL_RenderFillRect(renderer, &panelBounds);

    for (const auto& polygon : slide.polygons())
        fillPolygon(renderer, polygon, view, slideColor(polygon.color));
    for (const auto& line : slide.lines()) {
        setColor(renderer, slideColor(line.color));
        line2(renderer, view.px(line.x0), view.py(line.y0),
              view.px(line.x1), view.py(line.y1));
    }
    for (const auto& polygon : slide.polygons()) {
        setColor(renderer, slideColor(polygon.color));
        for (std::size_t i = 0; i < polygon.points.size(); ++i) {
            const auto& a = polygon.points[i];
            const auto& b = polygon.points[(i + 1) % polygon.points.size()];
            line2(renderer, view.px(a.first), view.py(a.second),
                  view.px(b.first), view.py(b.second));
        }
    }

    const bool phase = (static_cast<int>(time * 2.0)) & 1;
    drawMappedIndicators(renderer, indicators, view, channels, phase);
    drawSidePanel(renderer, width, height, slideAreaW, channels, phase);
}

} // namespace asodu::gui
