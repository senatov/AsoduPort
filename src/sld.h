#pragma once

// AutoCAD Slide (.sld) parser, format level 2.
// Reference: the format from the AutoCAD customization guide;
// decoding logic follows the open-source clautolisp slide.cpp decoder.

#include <string>
#include <utility>
#include <vector>

namespace asodu {

struct SldLine {
    int x0, y0, x1, y1;
    int color;
};

struct SldPolygon {
    std::vector<std::pair<int, int>> points;
    int color;
};

class Slide {
public:
    // Loads and decodes a .sld file. Returns false on any format error.
    bool load(const std::string& path);

    int width() const { return width_; }
    int height() const { return height_; }
    const std::string& name() const { return name_; }
    void setName(std::string n) { name_ = std::move(n); }

    const std::vector<SldLine>& lines() const { return lines_; }
    const std::vector<SldPolygon>& polygons() const { return polygons_; }

private:
    int width_ = 0;
    int height_ = 0;
    bool bigEndian_ = false;
    std::string name_;
    std::vector<SldLine> lines_;
    std::vector<SldPolygon> polygons_;
};

} // namespace asodu
