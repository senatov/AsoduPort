#include "layout.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace asodu {

std::vector<WindowLayoutEntry> LayoutStore::load() const {
    std::vector<WindowLayoutEntry> entries;
    std::ifstream input(path_);
    if (!input)
        return entries;

    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        WindowLayoutEntry entry;
        int visible = 0;
        if (!(row >> entry.kind >> entry.index >> entry.x0 >> entry.y0 >>
              entry.x1 >> entry.y1 >> visible))
            continue;
        row >> std::ws;
        if (!row.eof() || (visible != 0 && visible != 1))
            continue;
        entry.visible = visible == 1;
        entries.push_back(std::move(entry));
    }
    return entries;
}

bool LayoutStore::save(const std::vector<WindowLayoutEntry>& entries) const {
    if (path_.empty())
        return false;
    const std::string temporaryPath = path_ + ".tmp";
    {
        std::ofstream output(temporaryPath, std::ios::trunc);
        if (!output)
            return false;
        for (const WindowLayoutEntry& entry : entries)
            output << entry.kind << ' ' << entry.index << ' ' << entry.x0 << ' '
                   << entry.y0 << ' ' << entry.x1 << ' ' << entry.y1 << ' '
                   << (entry.visible ? 1 : 0) << '\n';
        output.close();
        if (!output) {
            std::error_code ignored;
            std::filesystem::remove(temporaryPath, ignored);
            return false;
        }
    }

    std::error_code error;
    std::filesystem::rename(temporaryPath, path_, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporaryPath, ignored);
        return false;
    }
    return true;
}

} // namespace asodu
