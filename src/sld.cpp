#include "sld.h"

#include <fstream>
#include <vector>

namespace asodu {

namespace {

// Byte reader over the record area; word order follows the header marker.
class Reader {
public:
    Reader(const std::vector<unsigned char>& bytes, bool bigEndian)
        : b_(bytes), big_(bigEndian) {}

    bool has(int count) const { return (int)b_.size() - at_ >= count; }

    int octet() {
        return at_ < (int)b_.size() ? b_[at_++] : 0;
    }
    int signedOctet() { return (signed char)octet(); }

    int word() { // 16 bits
        int first = octet(), second = octet();
        return big_ ? (first << 8 | second) : (second << 8 | first);
    }
    int signedWord() { return (short)word(); }

private:
    const std::vector<unsigned char>& b_;
    int at_ = 0;
    bool big_;
};

} // namespace

bool Slide::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),
                                    std::istreambuf_iterator<char>());

    static const unsigned char magic[17] = {
        'A','u','t','o','C','A','D',' ','S','l','i','d','e','\r','\n',0x1a,0x00
    };
    const int header = 31;
    if (data.size() < header)
        return false;
    for (int i = 0; i < 17; ++i)
        if (data[i] != magic[i])
            return false;
    if (data[17] != 86 || data[18] != 2)
        return false;

    // Byte-order marker at 29..30: 12 34 = big endian, 34 12 = little endian.
    if (data[29] == 0x12 && data[30] == 0x34)
        bigEndian_ = true;
    else if (data[29] == 0x34 && data[30] == 0x12)
        bigEndian_ = false;
    else
        return false;

    Reader head(data, bigEndian_);
    // Skip to offset 19 (width), then height.
    for (int i = 0; i < 19; ++i)
        head.octet();
    width_ = head.word();
    height_ = head.word();
    if (width_ == 0 || height_ == 0)
        return false;

    std::vector<unsigned char> rec(data.begin() + header, data.end());
    Reader r(rec, bigEndian_);

    lines_.clear();
    polygons_.clear();
    int x = 0, y = 0, color = 7;
    bool filling = false;
    SldPolygon poly;
    poly.color = color;

    while (r.has(2)) {
        int record = r.word();
        int kind = record >> 8;
        int low = record & 255;
        int near = (signed char)low;

        if (kind < 0x80) {
            // Full line: fromX is the whole record word, then fromY, toX, toY.
            if (!r.has(6)) break;
            int fromY = r.signedWord();
            int toX = r.signedWord(), toY = r.signedWord();
            x = record;
            y = fromY;
            lines_.push_back({x, y, toX, toY, color});
        } else if (kind == 0xFB) {
            // Line near the last point (byte deltas).
            if (!r.has(3)) break;
            int fromY = y + r.signedOctet();
            int toX = x + r.signedOctet(), toY = y + r.signedOctet();
            x += near;
            y = fromY;
            lines_.push_back({x, y, toX, toY, color});
        } else if (kind == 0xFE) {
            // Line from the last point.
            if (!r.has(1)) break;
            int toX = x + near, toY = y + r.signedOctet();
            lines_.push_back({x, y, toX, toY, color});
            x = toX;
            y = toY;
        } else if (kind == 0xFD) {
            // Polygon: the Y of the first and of the last point is negative.
            if (!r.has(4)) break;
            int cornerX = r.signedWord(), cornerY = r.signedWord();
            if (cornerY >= 0) {
                if (filling)
                    poly.points.push_back({cornerX, cornerY});
            } else if (filling && !poly.points.empty()) {
                poly.color = color;
                polygons_.push_back(poly);
                poly.points.clear();
                filling = false;
            } else {
                filling = true;
                poly.points.clear();
            }
        } else if (kind == 0xFF) {
            color = low; // another colour
        } else if (kind != 0xF7) {
            break; // 0xFC = end, or something unknown
        }
    }
    return true;
}

} // namespace asodu
