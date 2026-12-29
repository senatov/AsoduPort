#pragma once

#include <string>
#include <utility>
#include <vector>

namespace asodu {

struct WindowLayoutEntry {
    std::string kind;
    int index = 0;
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    bool visible = true;
};

// File-format boundary for window geometry. It deliberately knows nothing
// about tvision, TWindow, rendering, or application commands.
class LayoutStore {
public:
    explicit LayoutStore(std::string path) : path_(std::move(path)) {}

    std::vector<WindowLayoutEntry> load() const;
    bool save(const std::vector<WindowLayoutEntry>& entries) const;

private:
    std::string path_;
};

} // namespace asodu
