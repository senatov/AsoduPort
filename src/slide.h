#pragma once

// Runtime vector-slide model. Files use the versioned asodu-vector-1 JSON
// format produced by tools/sld2svg; legacy SLD decoding lives in the converter.

#include <string>
#include <utility>
#include <vector>

namespace asodu {

struct SlideLine {
    int x0, y0, x1, y1;
    int color;
};

struct SlidePolygon {
    std::vector<std::pair<int, int>> points;
    int color;
};

class Slide {
public:
    // Loads an asodu-vector-1 JSON file. Returns false on any format error.
    bool load(const std::string& path);

    int width() const { return width_; }
    int height() const { return height_; }
    const std::string& name() const { return name_; }
    void setName(std::string name) { name_ = std::move(name); }

    const std::vector<SlideLine>& lines() const { return lines_; }
    const std::vector<SlidePolygon>& polygons() const { return polygons_; }

private:
    int width_ = 0;
    int height_ = 0;
    std::string name_;
    std::vector<SlideLine> lines_;
    std::vector<SlidePolygon> polygons_;
};

} // namespace asodu
