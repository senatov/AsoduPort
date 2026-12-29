#pragma once

// Braille dot canvas: each character cell holds 2x4 dots.
// Used by the mimic diagram view (src/mimic.cpp).

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace asodu {

class BrailleCanvas {
public:
    BrailleCanvas(int widthCells, int heightCells)
        : w_(widthCells), h_(heightCells), W_(widthCells * 2), H_(heightCells * 4),
          dots_((size_t)W_ * H_, 0) {}

    int width() const { return W_; }  // dots
    int height() const { return H_; } // dots

    void clear() { std::fill(dots_.begin(), dots_.end(), 0); }

    void setDot(int x, int y) {
        if (x >= 0 && x < W_ && y >= 0 && y < H_)
            dots_[(size_t)y * W_ + x] = 1;
    }

    void line(int x0, int y0, int x1, int y1) { // Bresenham
        int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx - dy, x = x0, y = y0;
        for (;;) {
            setDot(x, y);
            if (x == x1 && y == y1) break;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x += sx; }
            if (e2 < dx) { err += dx; y += sy; }
        }
    }

    void fillRect(int x0, int y0, int x1, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                setDot(x, y);
    }

    void fillCircle(int cx, int cy, int r) {
        for (int dy = -r; dy <= r; ++dy) {
            int span = (int)std::sqrt((double)(r * r - dy * dy));
            for (int dx = -span; dx <= span; ++dx)
                setDot(cx + dx, cy + dy);
        }
    }

    void circleOutline(int cx, int cy, int r) {
        for (int i = 0; i < 48; ++i) {
            double a = 2.0 * 3.14159265358979323846 * i / 48.0;
            setDot(cx + (int)(r * std::cos(a) + 0.5),
                   cy + (int)(r * std::sin(a) + 0.5));
        }
    }

    // One cell row (0..h-1) as a UTF-8 string of w_ braille characters.
    std::string row(int cy) const {
        static const unsigned bits[2][4] = {
            {0x01, 0x02, 0x04, 0x40},
            {0x08, 0x10, 0x20, 0x80}
        };
        std::string s;
        s.reserve((size_t)w_ * 3);
        for (int cx = 0; cx < w_; ++cx) {
            unsigned cp = 0x2800;
            for (int dy = 0; dy < 4; ++dy)
                for (int dx = 0; dx < 2; ++dx)
                    if (dots_[(size_t)(4 * cy + dy) * W_ + 2 * cx + dx])
                        cp |= bits[dx][dy];
            s += (char)(0xE0 | (cp >> 12));
            s += (char)(0x80 | ((cp >> 6) & 0x3F));
            s += (char)(0x80 | (cp & 0x3F));
        }
        return s;
    }

private:
    int w_, h_, W_, H_;
    std::vector<unsigned char> dots_;
};

} // namespace asodu
