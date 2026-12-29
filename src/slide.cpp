#include "slide.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <string_view>
#include <utility>

namespace asodu {
namespace {

struct Json {
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Json> array;
    std::map<std::string, Json> object;

    const Json* get(std::string_view key) const {
        if (type != Type::Object)
            return nullptr;
        const auto it = object.find(std::string(key));
        return it == object.end() ? nullptr : &it->second;
    }
};

void appendUtf8(std::string& output, unsigned codepoint) {
    if (codepoint <= 0x7F) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FF) {
        output.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        output.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else {
        output.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
}

class JsonParser {
public:
    explicit JsonParser(const std::string& text) : text_(text) {}

    bool parse(Json& output) {
        if (!parseValue(output, 0))
            return false;
        skipWhitespace();
        return position_ == text_.size();
    }

private:
    void skipWhitespace() {
        while (position_ < text_.size()) {
            const char c = text_[position_];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
                break;
            ++position_;
        }
    }

    bool take(char expected) {
        skipWhitespace();
        if (position_ >= text_.size() || text_[position_] != expected)
            return false;
        ++position_;
        return true;
    }

    bool literal(std::string_view value) {
        if (text_.compare(position_, value.size(), value) != 0)
            return false;
        position_ += value.size();
        return true;
    }

    bool hex4(unsigned& value) {
        if (text_.size() - position_ < 4)
            return false;
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[position_++];
            value <<= 4;
            if (c >= '0' && c <= '9')
                value += static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f')
                value += static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                value += static_cast<unsigned>(c - 'A' + 10);
            else
                return false;
        }
        return true;
    }

    bool parseString(std::string& output) {
        skipWhitespace();
        if (position_ >= text_.size() || text_[position_++] != '"')
            return false;
        output.clear();
        while (position_ < text_.size()) {
            const unsigned char c = static_cast<unsigned char>(text_[position_++]);
            if (c == '"')
                return true;
            if (c < 0x20)
                return false;
            if (c != '\\') {
                output.push_back(static_cast<char>(c));
                continue;
            }
            if (position_ >= text_.size())
                return false;
            const char escape = text_[position_++];
            switch (escape) {
                case '"': output.push_back('"'); break;
                case '\\': output.push_back('\\'); break;
                case '/': output.push_back('/'); break;
                case 'b': output.push_back('\b'); break;
                case 'f': output.push_back('\f'); break;
                case 'n': output.push_back('\n'); break;
                case 'r': output.push_back('\r'); break;
                case 't': output.push_back('\t'); break;
                case 'u': {
                    unsigned first = 0;
                    if (!hex4(first))
                        return false;
                    unsigned codepoint = first;
                    if (first >= 0xD800 && first <= 0xDBFF) {
                        if (text_.size() - position_ < 6 ||
                            text_[position_] != '\\' || text_[position_ + 1] != 'u')
                            return false;
                        position_ += 2;
                        unsigned second = 0;
                        if (!hex4(second) || second < 0xDC00 || second > 0xDFFF)
                            return false;
                        codepoint = 0x10000 + ((first - 0xD800) << 10) +
                                    (second - 0xDC00);
                    } else if (first >= 0xDC00 && first <= 0xDFFF) {
                        return false;
                    }
                    appendUtf8(output, codepoint);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool parseNumber(Json& output) {
        skipWhitespace();
        const std::size_t start = position_;
        if (position_ < text_.size() && text_[position_] == '-')
            ++position_;
        if (position_ >= text_.size())
            return false;
        if (text_[position_] == '0') {
            ++position_;
        } else {
            if (text_[position_] < '1' || text_[position_] > '9')
                return false;
            while (position_ < text_.size() && text_[position_] >= '0' &&
                   text_[position_] <= '9')
                ++position_;
        }
        if (position_ < text_.size() && text_[position_] == '.') {
            ++position_;
            const std::size_t digits = position_;
            while (position_ < text_.size() && text_[position_] >= '0' &&
                   text_[position_] <= '9')
                ++position_;
            if (digits == position_)
                return false;
        }
        if (position_ < text_.size() &&
            (text_[position_] == 'e' || text_[position_] == 'E')) {
            ++position_;
            if (position_ < text_.size() &&
                (text_[position_] == '+' || text_[position_] == '-'))
                ++position_;
            const std::size_t digits = position_;
            while (position_ < text_.size() && text_[position_] >= '0' &&
                   text_[position_] <= '9')
                ++position_;
            if (digits == position_)
                return false;
        }
        const std::string token = text_.substr(start, position_ - start);
        char* end = nullptr;
        errno = 0;
        const double value = std::strtod(token.c_str(), &end);
        if (end != token.c_str() + token.size() || errno == ERANGE ||
            !std::isfinite(value))
            return false;
        output = Json{};
        output.type = Json::Type::Number;
        output.number = value;
        return true;
    }

    bool parseArray(Json& output, int depth) {
        if (!take('['))
            return false;
        output = Json{};
        output.type = Json::Type::Array;
        skipWhitespace();
        if (position_ < text_.size() && text_[position_] == ']') {
            ++position_;
            return true;
        }
        while (position_ < text_.size()) {
            output.array.emplace_back();
            if (!parseValue(output.array.back(), depth + 1))
                return false;
            skipWhitespace();
            if (position_ < text_.size() && text_[position_] == ']') {
                ++position_;
                return true;
            }
            if (!take(','))
                return false;
        }
        return false;
    }

    bool parseObject(Json& output, int depth) {
        if (!take('{'))
            return false;
        output = Json{};
        output.type = Json::Type::Object;
        skipWhitespace();
        if (position_ < text_.size() && text_[position_] == '}') {
            ++position_;
            return true;
        }
        while (position_ < text_.size()) {
            std::string key;
            if (!parseString(key) || !take(':'))
                return false;
            Json value;
            if (!parseValue(value, depth + 1))
                return false;
            const auto inserted = output.object.emplace(std::move(key), std::move(value));
            if (!inserted.second)
                return false;
            skipWhitespace();
            if (position_ < text_.size() && text_[position_] == '}') {
                ++position_;
                return true;
            }
            if (!take(','))
                return false;
        }
        return false;
    }

    bool parseValue(Json& output, int depth) {
        if (depth > 64)
            return false;
        skipWhitespace();
        if (position_ >= text_.size())
            return false;
        switch (text_[position_]) {
            case '{': return parseObject(output, depth);
            case '[': return parseArray(output, depth);
            case '"':
                output = Json{};
                output.type = Json::Type::String;
                return parseString(output.string);
            case 't':
                if (!literal("true"))
                    return false;
                output = Json{};
                output.type = Json::Type::Bool;
                output.boolean = true;
                return true;
            case 'f':
                if (!literal("false"))
                    return false;
                output = Json{};
                output.type = Json::Type::Bool;
                return true;
            case 'n':
                if (!literal("null"))
                    return false;
                output = Json{};
                return true;
            default: return parseNumber(output);
        }
    }

    const std::string& text_;
    std::size_t position_ = 0;
};

bool integer(const Json* value, int& output) {
    if (!value || value->type != Json::Type::Number ||
        !std::isfinite(value->number) || std::floor(value->number) != value->number ||
        value->number < std::numeric_limits<int>::min() ||
        value->number > std::numeric_limits<int>::max())
        return false;
    output = static_cast<int>(value->number);
    return true;
}

bool integerMember(const Json& object, std::string_view name, int& output) {
    return integer(object.get(name), output);
}

} // namespace

bool Slide::load(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    const std::string data((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
    if (input.bad())
        return false;
    Json root;
    if (!JsonParser(data).parse(root) || root.type != Json::Type::Object)
        return false;
    const Json* format = root.get("format");
    if (!format || format->type != Json::Type::String ||
        format->string != "asodu-vector-1")
        return false;

    Slide parsed;
    if (!integerMember(root, "width", parsed.width_) ||
        !integerMember(root, "height", parsed.height_) ||
        parsed.width_ <= 0 || parsed.height_ <= 0)
        return false;
    const Json* lines = root.get("lines");
    const Json* polygons = root.get("polygons");
    if (!lines || lines->type != Json::Type::Array ||
        !polygons || polygons->type != Json::Type::Array)
        return false;

    for (const Json& item : lines->array) {
        if (item.type != Json::Type::Object)
            return false;
        SlideLine line{};
        if (!integerMember(item, "x0", line.x0) ||
            !integerMember(item, "y0", line.y0) ||
            !integerMember(item, "x1", line.x1) ||
            !integerMember(item, "y1", line.y1) ||
            !integerMember(item, "color", line.color) ||
            line.color < 0 || line.color > 255)
            return false;
        parsed.lines_.push_back(line);
    }
    for (const Json& item : polygons->array) {
        if (item.type != Json::Type::Object)
            return false;
        SlidePolygon polygon;
        if (!integerMember(item, "color", polygon.color) ||
            polygon.color < 0 || polygon.color > 255)
            return false;
        const Json* points = item.get("points");
        if (!points || points->type != Json::Type::Array)
            return false;
        for (const Json& point : points->array) {
            if (point.type != Json::Type::Array || point.array.size() != 2)
                return false;
            int x = 0, y = 0;
            if (!integer(&point.array[0], x) || !integer(&point.array[1], y))
                return false;
            polygon.points.emplace_back(x, y);
        }
        parsed.polygons_.push_back(std::move(polygon));
    }

    *this = std::move(parsed);
    return true;
}

} // namespace asodu
