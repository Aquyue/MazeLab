#include "common/MazeIO.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <limits>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace mazelab {
namespace {

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    bool integral = false;
    std::int64_t integer = 0;
    std::string text;
    std::vector<JsonValue> items;
    std::vector<std::pair<std::string, JsonValue>> members;

    const JsonValue* find(std::string_view key) const {
        for (const auto& member : members)
            if (member.first == key)
                return &member.second;
        return nullptr;
    }
};

class JsonParser {
  public:
    explicit JsonParser(const std::string& text) : text_(text) {}

    bool parse(JsonValue& out, std::string& error) {
        skipSpace();
        if (!parseValue(out, error, 0))
            return false;
        skipSpace();
        if (pos_ != text_.size()) {
            error = "顶层值之后还有多余字符";
            return false;
        }
        return true;
    }

  private:
    const std::string& text_;
    std::size_t pos_ = 0;

    void skipSpace() {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
                ++pos_;
            else
                break;
        }
    }

    bool literal(std::string_view word) {
        if (text_.compare(pos_, word.size(), word) != 0)
            return false;
        pos_ += word.size();
        return true;
    }

    bool parseValue(JsonValue& out, std::string& error, int depth) {
        if (depth > 64) {
            error = "嵌套层数超过 64";
            return false;
        }
        skipSpace();
        if (pos_ >= text_.size()) {
            error = "内容意外结束";
            return false;
        }
        const char c = text_[pos_];
        if (c == '{')
            return parseObject(out, error, depth);
        if (c == '[')
            return parseArray(out, error, depth);
        if (c == '"') {
            out.type = JsonValue::Type::String;
            return parseString(out.text, error);
        }
        if (literal("true")) {
            out.type = JsonValue::Type::Bool;
            out.boolean = true;
            return true;
        }
        if (literal("false")) {
            out.type = JsonValue::Type::Bool;
            out.boolean = false;
            return true;
        }
        if (literal("null")) {
            out.type = JsonValue::Type::Null;
            return true;
        }
        if (c == '-' || (c >= '0' && c <= '9'))
            return parseNumber(out, error);
        error = std::string("出现非法字符 '") + c + "'";
        return false;
    }

    bool parseObject(JsonValue& out, std::string& error, int depth) {
        out.type = JsonValue::Type::Object;
        ++pos_;
        skipSpace();
        if (pos_ < text_.size() && text_[pos_] == '}') {
            ++pos_;
            return true;
        }
        while (true) {
            skipSpace();
            if (pos_ >= text_.size() || text_[pos_] != '"') {
                error = "对象缺少键名";
                return false;
            }
            std::string key;
            if (!parseString(key, error))
                return false;
            skipSpace();
            if (pos_ >= text_.size() || text_[pos_] != ':') {
                error = "对象键名后缺少冒号";
                return false;
            }
            ++pos_;
            JsonValue value;
            if (!parseValue(value, error, depth + 1))
                return false;
            if (out.find(key) != nullptr) {
                error = "对象出现重复键 \"" + key + "\"";
                return false;
            }
            out.members.emplace_back(std::move(key), std::move(value));
            skipSpace();
            if (pos_ >= text_.size()) {
                error = "对象未闭合";
                return false;
            }
            if (text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (text_[pos_] == '}') {
                ++pos_;
                return true;
            }
            error = "对象成员之间缺少逗号或右花括号";
            return false;
        }
    }

    bool parseArray(JsonValue& out, std::string& error, int depth) {
        out.type = JsonValue::Type::Array;
        ++pos_;
        skipSpace();
        if (pos_ < text_.size() && text_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (true) {
            JsonValue value;
            if (!parseValue(value, error, depth + 1))
                return false;
            out.items.push_back(std::move(value));
            skipSpace();
            if (pos_ >= text_.size()) {
                error = "数组未闭合";
                return false;
            }
            if (text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (text_[pos_] == ']') {
                ++pos_;
                return true;
            }
            error = "数组元素之间缺少逗号或右方括号";
            return false;
        }
    }

    bool parseHex4(std::uint32_t& value, std::string& error) {
        if (pos_ + 4 > text_.size()) {
            error = "\\u 转义不完整";
            return false;
        }
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char h = text_[pos_++];
            value <<= 4;
            if (h >= '0' && h <= '9')
                value |= static_cast<std::uint32_t>(h - '0');
            else if (h >= 'a' && h <= 'f')
                value |= static_cast<std::uint32_t>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F')
                value |= static_cast<std::uint32_t>(h - 'A' + 10);
            else {
                error = "\\u 转义含非十六进制字符";
                return false;
            }
        }
        return true;
    }

    static void appendUtf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool parseString(std::string& out, std::string& error) {
        ++pos_;
        out.clear();
        while (true) {
            if (pos_ >= text_.size()) {
                error = "字符串未闭合";
                return false;
            }
            const unsigned char c = static_cast<unsigned char>(text_[pos_]);
            if (c == '"') {
                ++pos_;
                return true;
            }
            if (c < 0x20) {
                error = "字符串包含未转义控制字符";
                return false;
            }
            if (c != '\\') {
                out.push_back(static_cast<char>(c));
                ++pos_;
                continue;
            }
            ++pos_;
            if (pos_ >= text_.size()) {
                error = "转义序列不完整";
                return false;
            }
            const char escape = text_[pos_++];
            switch (escape) {
            case '"':
                out.push_back('"');
                break;
            case '\\':
                out.push_back('\\');
                break;
            case '/':
                out.push_back('/');
                break;
            case 'b':
                out.push_back('\b');
                break;
            case 'f':
                out.push_back('\f');
                break;
            case 'n':
                out.push_back('\n');
                break;
            case 'r':
                out.push_back('\r');
                break;
            case 't':
                out.push_back('\t');
                break;
            case 'u': {
                std::uint32_t cp = 0;
                if (!parseHex4(cp, error))
                    return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    if (pos_ + 1 >= text_.size() || text_[pos_] != '\\' ||
                        text_[pos_ + 1] != 'u') {
                        error = "高位代理缺少配对的 \\u 低位代理";
                        return false;
                    }
                    pos_ += 2;
                    std::uint32_t low = 0;
                    if (!parseHex4(low, error))
                        return false;
                    if (low < 0xDC00 || low > 0xDFFF) {
                        error = "低位代理取值非法";
                        return false;
                    }
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    error = "出现孤立低位代理";
                    return false;
                }
                appendUtf8(out, cp);
                break;
            }
            default:
                error = std::string("非法转义 \\") + escape;
                return false;
            }
        }
    }

    bool parseNumber(JsonValue& out, std::string& error) {
        const std::size_t begin = pos_;
        if (text_[pos_] == '-')
            ++pos_;
        if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
            error = "数字缺少整数部分";
            return false;
        }
        if (text_[pos_] == '0')
            ++pos_;
        else
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9')
                ++pos_;
        bool isInteger = true;
        if (pos_ < text_.size() && text_[pos_] == '.') {
            isInteger = false;
            ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
                error = "小数部分为空";
                return false;
            }
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9')
                ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            isInteger = false;
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-'))
                ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
                error = "指数部分为空";
                return false;
            }
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9')
                ++pos_;
        }
        const std::string token = text_.substr(begin, pos_ - begin);
        out.type = JsonValue::Type::Number;
        out.number = std::strtod(token.c_str(), nullptr);
        if (isInteger) {
            errno = 0;
            char* end = nullptr;
            const long long value = std::strtoll(token.c_str(), &end, 10);
            if (errno == 0 && end != nullptr && *end == '\0') {
                out.integral = true;
                out.integer = static_cast<std::int64_t>(value);
            }
        }
        return true;
    }
};

std::string childPath(const std::string& base, const std::string& key) {
    return base.empty() ? key : base + "." + key;
}

const JsonValue* requireMember(const JsonValue& object, const std::string& base,
                               const char* key, std::string& error) {
    const JsonValue* value = object.find(key);
    if (value == nullptr)
        error = childPath(base, key) + " 缺失";
    return value;
}

bool requireObject(const JsonValue& value, const std::string& path, std::string& error) {
    if (value.type != JsonValue::Type::Object) {
        error = path + " 必须是对象";
        return false;
    }
    return true;
}

bool requireArray(const JsonValue& value, const std::string& path, std::string& error) {
    if (value.type != JsonValue::Type::Array) {
        error = path + " 必须是数组";
        return false;
    }
    return true;
}

bool requireString(const JsonValue& value, const std::string& path, std::string& out,
                   std::string& error) {
    if (value.type != JsonValue::Type::String) {
        error = path + " 必须是字符串";
        return false;
    }
    out = value.text;
    if (out.empty()) {
        error = path + " 不能为空";
        return false;
    }
    return true;
}

bool requireInt(const JsonValue& value, const std::string& path, std::int64_t low,
                std::int64_t high, std::int64_t& out, std::string& error) {
    if (value.type != JsonValue::Type::Number || !value.integral) {
        error = path + " 必须是整数";
        return false;
    }
    if (value.integer < low || value.integer > high) {
        std::ostringstream message;
        message << path << " 必须位于 " << low << ".." << high << "，实际为 " << value.integer;
        error = message.str();
        return false;
    }
    out = value.integer;
    return true;
}

bool requirePosition(const JsonValue& value, const std::string& path, const Maze& maze,
                     Position& out, std::string& error) {
    if (!requireArray(value, path, error))
        return false;
    const bool multi = maze.floors() > 1;
    if (value.items.size() != (multi ? 3 : 2)) {
        error = path + (multi ? " expected [row, col, floor]" : " 必须是两个整数的 [row, col]");
        return false;
    }
    std::int64_t row = 0, col = 0, floor = 0;
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    if (!requireInt(value.items[0], path + "[0]", kMin, kMax, row, error))
        return false;
    if (!requireInt(value.items[1], path + "[1]", kMin, kMax, col, error))
        return false;
    if (multi && !requireInt(value.items[2], path + "[2]", 0, maze.floors() - 1, floor, error))
        return false;
    if (row < 0 || row >= maze.rows() || col < 0 || col >= maze.cols()) {
        error = path + " 越界";
        return false;
    }
    out = Position{static_cast<int>(row), static_cast<int>(col), static_cast<int>(floor)};
    return true;
}

const char* kindName(SpecialKind kind) {
    switch (kind) {
    case SpecialKind::Key:
        return "key";
    case SpecialKind::Door:
        return "door";
    case SpecialKind::Portal:
        return "portal";
    case SpecialKind::Trap:
        return "trap";
    case SpecialKind::Switch:
        return "switch";
    case SpecialKind::Gate:
        return "gate";
    }
    return "key";
}

bool parseKind(const std::string& name, SpecialKind& kind) {
    if (name == "key")
        kind = SpecialKind::Key;
    else if (name == "door")
        kind = SpecialKind::Door;
    else if (name == "portal")
        kind = SpecialKind::Portal;
    else if (name == "trap")
        kind = SpecialKind::Trap;
    else if (name == "switch")
        kind = SpecialKind::Switch;
    else if (name == "gate")
        kind = SpecialKind::Gate;
    else
        return false;
    return true;
}

bool requireGenerator(const std::string& name, std::string& error) {
    if (name == "Kruskal" || name == "Prim" || name == "Manual")
        return true;
    error = "generator 只能是 Kruskal、Prim 或 Manual，实际为 \"" + name + "\"";
    return false;
}

std::string escapeJson(const std::string& text) {
    std::ostringstream out;
    out << '"';
    for (const unsigned char c : text) {
        switch (c) {
        case '"':
            out << "\\\"";
            break;
        case '\\':
            out << "\\\\";
            break;
        case '\n':
            out << "\\n";
            break;
        case '\r':
            out << "\\r";
            break;
        case '\t':
            out << "\\t";
            break;
        default:
            if (c < 0x20) {
                static const char* digits = "0123456789abcdef";
                out << "\\u00" << digits[(c >> 4) & 0xF] << digits[c & 0xF];
            } else {
                out << static_cast<char>(c);
            }
        }
    }
    out << '"';
    return out.str();
}

LoadResult fail(LoadResult result, const std::string& code, const std::string& message) {
    result.success = false;
    result.errorCode = code;
    result.message = message;
    result.maze.reset();
    return result;
}

bool decodeWalls(const JsonValue& root, const std::string& base, Maze& maze, int floor,
                 std::string& error) {
    const int rows = maze.rows(), cols = maze.cols();
    const JsonValue* walls = requireMember(root, base, "walls", error);
    if (walls == nullptr)
        return false;
    if (!requireArray(*walls, childPath(base, "walls"), error))
        return false;
    if (static_cast<int>(walls->items.size()) != rows) {
        error = childPath(base, "walls") + " 的行数与 rows 不一致";
        return false;
    }
    for (int r = 0; r < rows; ++r) {
        const JsonValue& line = walls->items[static_cast<std::size_t>(r)];
        std::ostringstream linePath;
        linePath << childPath(base, "walls") << '[' << r << ']';
        if (!requireArray(line, linePath.str(), error))
            return false;
        if (static_cast<int>(line.items.size()) != cols) {
            error = linePath.str() + " 的列数与 cols 不一致";
            return false;
        }
        for (int c = 0; c < cols; ++c) {
            std::ostringstream cellPath;
            cellPath << linePath.str() << '[' << c << ']';
            std::int64_t value = 0;
            if (!requireInt(line.items[static_cast<std::size_t>(c)], cellPath.str(), 0, 15, value,
                            error))
                return false;
            maze.setWalls(Position{r, c, floor}, static_cast<std::uint8_t>(value));
        }
    }
    return true;
}

bool decodeStairs(const JsonValue& root, Maze& maze, std::string& error) {
    const auto* stairs = requireMember(root, "maze", "stairs", error);
    if (!stairs || !requireArray(*stairs, "maze.stairs", error))
        return false;
    for (std::size_t i = 0; i < stairs->items.size(); ++i) {
        const auto path = "maze.stairs[" + std::to_string(i) + "]";
        const auto& entry = stairs->items[i];
        std::int64_t id;
        StairConnection stair;
        if (!requireObject(entry, path, error))
            return false;
        const auto* number = requireMember(entry, path, "id", error);
        const auto* lower = requireMember(entry, path, "lower", error);
        const auto* upper = requireMember(entry, path, "upper", error);
        if (!number || !lower || !upper || !requireInt(*number, path + ".id", i, i, id, error) ||
            !requirePosition(*lower, path + ".lower", maze, stair.lower, error) ||
            !requirePosition(*upper, path + ".upper", maze, stair.upper, error))
            return false;
        try {
            maze.addStair(stair);
        } catch (const std::exception& ex) {
            error = path + ": " + ex.what();
            return false;
        }
    }
    return true;
}

bool decodeSpecials(const JsonValue& root, const std::string& base, Maze& maze,
                    std::string& error) {
    const JsonValue* specials = requireMember(root, base, "specials", error);
    if (specials == nullptr)
        return false;
    if (!requireArray(*specials, childPath(base, "specials"), error))
        return false;
    for (std::size_t i = 0; i < specials->items.size(); ++i) {
        std::ostringstream itemPath;
        itemPath << childPath(base, "specials") << '[' << i << ']';
        const JsonValue& item = specials->items[i];
        if (!requireObject(item, itemPath.str(), error))
            return false;
        const JsonValue* kindValue = requireMember(item, itemPath.str(), "kind", error);
        if (kindValue == nullptr)
            return false;
        std::string kindText;
        if (!requireString(*kindValue, childPath(itemPath.str(), "kind"), kindText, error))
            return false;
        SpecialElement element;
        if (!parseKind(kindText, element.kind)) {
            error = childPath(itemPath.str(), "kind") + " 不是合法机制名 \"" + kindText + "\"";
            return false;
        }
        const JsonValue* atValue = requireMember(item, itemPath.str(), "at", error);
        if (atValue == nullptr)
            return false;
        if (!requirePosition(*atValue, childPath(itemPath.str(), "at"), maze,
                             element.at, error))
            return false;
        if (element.kind == SpecialKind::Trap) {
            const JsonValue* penaltyValue = requireMember(item, itemPath.str(), "penalty", error);
            if (penaltyValue == nullptr)
                return false;
            std::int64_t penalty = 0;
            if (!requireInt(*penaltyValue, childPath(itemPath.str(), "penalty"), 1, 99, penalty,
                            error))
                return false;
            element.penalty = static_cast<int>(penalty);
        } else {
            const JsonValue* idValue = requireMember(item, itemPath.str(), "id", error);
            if (idValue == nullptr)
                return false;
            std::int64_t id = 0;
            if (!requireInt(*idValue, childPath(itemPath.str(), "id"), 0, 3, id, error))
                return false;
            element.id = static_cast<int>(id);
        }
        try {
            maze.setSpecial(element);
        } catch (const std::exception& ex) {
            error = itemPath.str() + " 无法放置：" + ex.what();
            return false;
        }
    }
    return true;
}

} // namespace

LoadResult MazeIO::parse(const std::string& text, const std::string& originPath) {
    LoadResult result;
    result.path = originPath;

    JsonValue root;
    std::string error;
    JsonParser parser(text);
    if (!parser.parse(root, error))
        return fail(result, "ParseError", error);
    if (!requireObject(root, "顶层", error))
        return fail(result, "SchemaError", error);

    const std::string base = "maze";
    const JsonValue* version = requireMember(root, base, "schemaVersion", error);
    if (version == nullptr)
        return fail(result, "SchemaError", error);
    std::int64_t schemaVersion = 0;
    constexpr std::int64_t kMaxInt = std::numeric_limits<std::int64_t>::max();
    if (!requireInt(*version, childPath(base, "schemaVersion"), 0, kMaxInt, schemaVersion, error))
        return fail(result, "SchemaError", error);
    if (schemaVersion != 1 && schemaVersion != 2)
        return fail(result, "SchemaError",
                    "不支持的 schemaVersion " + std::to_string(schemaVersion));
    const bool multi = schemaVersion == 2;
    std::int64_t floors = 1;
    if (multi) {
        const auto* value = requireMember(root, base, "floors", error);
        if (!value || !requireInt(*value, "maze.floors", 4, 4, floors, error))
            return fail(result, "SchemaError", error);
    }
    const int limit = multi ? 30 : 60;

    std::string id;
    const JsonValue* idValue = requireMember(root, base, "id", error);
    if (idValue == nullptr || !requireString(*idValue, childPath(base, "id"), id, error))
        return fail(result, "SchemaError", error);

    std::int64_t rows = 0, cols = 0, seed = 0;
    const JsonValue* rowsValue = requireMember(root, base, "rows", error);
    if (rowsValue == nullptr ||
        !requireInt(*rowsValue, childPath(base, "rows"), 1, limit, rows, error))
        return fail(result, "SchemaError", error);
    const JsonValue* colsValue = requireMember(root, base, "cols", error);
    if (colsValue == nullptr ||
        !requireInt(*colsValue, childPath(base, "cols"), 1, limit, cols, error))
        return fail(result, "SchemaError", error);
    const JsonValue* seedValue = requireMember(root, base, "seed", error);
    if (seedValue == nullptr ||
        !requireInt(*seedValue, childPath(base, "seed"), 0, 4294967295LL, seed, error))
        return fail(result, "SchemaError", error);

    std::string generator;
    const JsonValue* generatorValue = requireMember(root, base, "generator", error);
    if (generatorValue == nullptr ||
        !requireString(*generatorValue, childPath(base, "generator"), generator, error))
        return fail(result, "SchemaError", error);
    if (!requireGenerator(generator, error))
        return fail(result, "SchemaError", error);

    Maze maze(static_cast<int>(rows), static_cast<int>(cols), static_cast<int>(floors));
    maze.id = id;
    maze.seed = static_cast<std::uint32_t>(seed);
    maze.generator = generator;

    Position start, goal;
    const JsonValue* startValue = requireMember(root, base, "start", error);
    if (startValue == nullptr ||
        !requirePosition(*startValue, childPath(base, "start"), maze, start,
                         error))
        return fail(result, "SchemaError", error);
    const JsonValue* goalValue = requireMember(root, base, "goal", error);
    if (goalValue == nullptr ||
        !requirePosition(*goalValue, childPath(base, "goal"), maze, goal,
                         error))
        return fail(result, "SchemaError", error);
    maze.start = start;
    maze.goal = goal;

    if (multi) {
        const auto* layers = requireMember(root, base, "layers", error);
        if (!layers || !requireArray(*layers, "maze.layers", error))
            return fail(result, "SchemaError", error);
        if (layers->items.size() != static_cast<std::size_t>(floors))
            return fail(result, "SchemaError", "maze.layers must contain four layers");
        for (int floor = 0; floor < floors; ++floor) {
            const auto path = "maze.layers[" + std::to_string(floor) + "]";
            const auto& layer = layers->items[floor];
            if (!requireObject(layer, path, error) || !decodeWalls(layer, path, maze, floor, error))
                return fail(result, "SchemaError", error);
        }
        if (!decodeStairs(root, maze, error))
            return fail(result, "SchemaError", error);
    } else if (!decodeWalls(root, base, maze, 0, error))
        return fail(result, "SchemaError", error);
    if (!decodeSpecials(root, base, maze, error))
        return fail(result, "SchemaError", error);

    const StructureValidation validation = maze.validateStructure();
    if (!validation) {
        return fail(result, "SchemaError",
                    "结构校验失败：" + (validation.message.empty() ? std::string("未知原因")
                                                                  : validation.message));
    }

    result.success = true;
    result.errorCode.clear();
    result.message.clear();
    result.maze = std::move(maze);
    return result;
}

std::string MazeIO::serialize(const Maze& maze) {
    std::ostringstream out;
    const bool multi = maze.floors() > 1;
    auto position = [&](Position p) {
        out << '[' << p.row << ", " << p.col;
        if (multi)
            out << ", " << p.floor;
        out << ']';
    };
    out << "{\n";
    out << "  \"schemaVersion\": " << (multi ? 2 : 1) << ",\n";
    out << "  \"id\": " << escapeJson(maze.id) << ",\n";
    out << "  \"rows\": " << maze.rows() << ",\n";
    out << "  \"cols\": " << maze.cols() << ",\n";
    out << "  \"seed\": " << maze.seed << ",\n";
    out << "  \"generator\": " << escapeJson(maze.generator) << ",\n";
    out << "  \"start\": ";
    position(maze.start);
    out << ",\n  \"goal\": ";
    position(maze.goal);
    out << ",\n";
    if (multi)
        out << "  \"floors\": " << maze.floors() << ",\n  \"layers\": [\n";
    for (int floor = 0; floor < maze.floors(); ++floor) {
        out << (multi ? "    {\"walls\": [\n" : "  \"walls\": [\n");
        for (int r = 0; r < maze.rows(); ++r) {
            out << (multi ? "      [" : "    [");
            for (int c = 0; c < maze.cols(); ++c) {
                if (c > 0)
                    out << ", ";
                out << static_cast<unsigned>(maze.cell(Position{r, c, floor}).walls);
            }
            out << "]" << (r + 1 == maze.rows() ? "\n" : ",\n");
        }
        out << (multi ? (floor + 1 == maze.floors() ? "    ]}\n" : "    ]},\n") : "  ],\n");
    }
    if (multi) {
        out << "  ],\n  \"stairs\": [\n";
        for (std::size_t i = 0; i < maze.stairs().size(); ++i) {
            const auto& stair = maze.stairs()[i];
            out << "    {\"id\": " << i << ", \"lower\": ";
            position(stair.lower);
            out << ", \"upper\": ";
            position(stair.upper);
            out << (i + 1 == maze.stairs().size() ? "}\n" : "},\n");
        }
        out << "  ],\n";
    }
    const auto specials = maze.specials();
    if (specials.empty()) {
        out << "  \"specials\": []\n";
    } else {
        out << "  \"specials\": [\n";
        for (std::size_t i = 0; i < specials.size(); ++i) {
            const SpecialElement& element = specials[i];
            out << "    {\"kind\": \"" << kindName(element.kind) << "\", \"at\": ";
            position(element.at);
            if (element.kind == SpecialKind::Trap)
                out << ", \"penalty\": " << element.penalty;
            else
                out << ", \"id\": " << element.id;
            out << "}" << (i + 1 == specials.size() ? "\n" : ",\n");
        }
        out << "  ]\n";
    }
    out << "}\n";
    return out.str();
}

LoadResult MazeIO::load(const std::filesystem::path& filePath) {
    LoadResult result;
    result.path = filePath.string();

    std::error_code ec;
    const bool exists = std::filesystem::exists(filePath, ec);
    if (ec || !exists)
        return fail(result, "NotFound", "找不到文件：" + result.path);
    if (std::filesystem::is_directory(filePath, ec))
        return fail(result, "ReadError", "目标是目录而不是文件：" + result.path);

    std::ifstream input(filePath, std::ios::binary);
    if (!input)
        return fail(result, "ReadError", "无法打开文件：" + result.path);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad())
        return fail(result, "ReadError", "读取文件失败：" + result.path);

    return parse(buffer.str(), result.path);
}

SaveResult MazeIO::save(const Maze& maze, const std::filesystem::path& filePath) {
    SaveResult result;
    result.path = filePath.string();

    const StructureValidation validation = maze.validateStructure();
    if (!validation) {
        result.success = false;
        result.errorCode = "InvalidModel";
        result.message = "迷宫结构不合法，拒绝写出：" +
                         (validation.message.empty() ? std::string("未知原因") : validation.message);
        return result;
    }

    const std::string text = serialize(maze);
    std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
    if (!output) {
        result.success = false;
        result.errorCode = "WriteError";
        result.message = "无法写入文件：" + result.path;
        return result;
    }
    output << text;
    output.flush();
    if (!output) {
        result.success = false;
        result.errorCode = "WriteError";
        result.message = "写入文件失败：" + result.path;
        return result;
    }

    result.success = true;
    result.errorCode.clear();
    result.message.clear();
    return result;
}

#ifdef MAZELAB_WITH_QT
namespace {
std::filesystem::path fromQString(const QString& text) {
#ifdef _WIN32
    return std::filesystem::path(text.toStdWString());
#else
    return std::filesystem::path(text.toUtf8().constData());
#endif
}
} // namespace

LoadResult MazeIO::load(const QString& filePath) {
    return load(fromQString(filePath));
}

SaveResult MazeIO::save(const Maze& maze, const QString& filePath) {
    return save(maze, fromQString(filePath));
}
#endif

} // namespace mazelab
