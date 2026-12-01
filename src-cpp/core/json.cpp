#include "core/json.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace sdl {

namespace {
const JsonValue kNullValue;
const JsonArray kEmptyArray;
const JsonObject kEmptyObject;

void append_utf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

void escape_string(std::string& out, const std::string& s) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

class Parser {
public:
    explicit Parser(const std::string& src) : src_(src), pos_(0) {}

    std::optional<JsonValue> parse(std::string* err) {
        // Strip UTF-8 BOM if present
        if (src_.size() >= 3 &&
            static_cast<unsigned char>(src_[0]) == 0xEF &&
            static_cast<unsigned char>(src_[1]) == 0xBB &&
            static_cast<unsigned char>(src_[2]) == 0xBF) {
            pos_ = 3;
        }
        skip_ws();
        auto val = parse_value(0, err);
        if (!val) return std::nullopt;
        skip_ws();
        if (pos_ != src_.size()) {
            if (err) *err = "Unexpected trailing characters in JSON";
            return std::nullopt;
        }
        return val;
    }

private:
    const std::string& src_;
    size_t pos_;

    void skip_ws() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    std::optional<JsonValue> parse_value(int depth, std::string* err) {
        if (depth > 256) {
            if (err) *err = "JSON nesting too deep";
            return std::nullopt;
        }
        skip_ws();
        if (pos_ >= src_.size()) {
            if (err) *err = "Unexpected end of JSON";
            return std::nullopt;
        }
        char c = src_[pos_];
        if (c == 'n') return parse_literal("null", JsonValue(nullptr), err);
        if (c == 't') return parse_literal("true", JsonValue(true), err);
        if (c == 'f') return parse_literal("false", JsonValue(false), err);
        if (c == '"') {
            auto s = parse_string(err);
            if (!s) return std::nullopt;
            return JsonValue(std::move(*s));
        }
        if (c == '[') return parse_array(depth, err);
        if (c == '{') return parse_object(depth, err);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(err);
        if (err) *err = std::string("Unexpected token in JSON at offset ") + std::to_string(pos_);
        return std::nullopt;
    }

    std::optional<JsonValue> parse_literal(const char* lit, JsonValue val, std::string* err) {
        size_t len = std::char_traits<char>::length(lit);
        if (src_.compare(pos_, len, lit) == 0) {
            pos_ += len;
            return val;
        }
        if (err) *err = std::string("Invalid literal at offset ") + std::to_string(pos_);
        return std::nullopt;
    }

    bool parse_hex4(uint32_t& out) {
        if (pos_ + 4 > src_.size()) return false;
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = src_[pos_ + i];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(c - 'A' + 10);
            else return false;
        }
        pos_ += 4;
        out = v;
        return true;
    }

    std::optional<std::string> parse_string(std::string* err) {
        if (pos_ >= src_.size() || src_[pos_] != '"') {
            if (err) *err = "Expected string";
            return std::nullopt;
        }
        ++pos_;
        std::string out;
        while (pos_ < src_.size()) {
            unsigned char c = static_cast<unsigned char>(src_[pos_++]);
            if (c == '"') return out;
            if (c < 0x20) {
                if (err) *err = "Unescaped control character in JSON string";
                return std::nullopt;
            }
            if (c == '\\') {
                if (pos_ >= src_.size()) {
                    if (err) *err = "Unterminated escape in JSON string";
                    return std::nullopt;
                }
                char esc = src_[pos_++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!parse_hex4(cp)) {
                            if (err) *err = "Invalid \\uXXXX escape";
                            return std::nullopt;
                        }
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 2 <= src_.size() &&
                            src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                            pos_ += 2;
                            uint32_t low = 0;
                            if (!parse_hex4(low) || low < 0xDC00 || low > 0xDFFF) {
                                if (err) *err = "Invalid UTF-16 surrogate pair";
                                return std::nullopt;
                            }
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        if (err) *err = "Invalid escape sequence in JSON string";
                        return std::nullopt;
                }
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
        if (err) *err = "Unterminated JSON string";
        return std::nullopt;
    }

    std::optional<JsonValue> parse_number(std::string* err) {
        size_t start = pos_;
        bool is_float = false;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= src_.size()) {
            if (err) *err = "Invalid number";
            return std::nullopt;
        }
        if (src_[pos_] == '0') {
            ++pos_;
        } else if (src_[pos_] >= '1' && src_[pos_] <= '9') {
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        } else {
            if (err) *err = "Invalid number";
            return std::nullopt;
        }
        if (pos_ < src_.size() && src_[pos_] == '.') {
            is_float = true;
            ++pos_;
            if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
                if (err) *err = "Invalid fractional number";
                return std::nullopt;
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
            if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
                if (err) *err = "Invalid exponent in number";
                return std::nullopt;
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        std::string token = src_.substr(start, pos_ - start);
        if (!is_float) {
            char* endptr = nullptr;
            long long v = std::strtoll(token.c_str(), &endptr, 10);
            if (endptr == token.c_str() + token.size() && errno != ERANGE) {
                return JsonValue(static_cast<int64_t>(v));
            }
        }
        char* endptr = nullptr;
        double d = std::strtod(token.c_str(), &endptr);
        if (endptr != token.c_str() + token.size()) {
            if (err) *err = "Failed to parse number";
            return std::nullopt;
        }
        return JsonValue(d);
    }

    std::optional<JsonValue> parse_array(int depth, std::string* err) {
        ++pos_; // '['
        JsonArray arr;
        skip_ws();
        if (pos_ < src_.size() && src_[pos_] == ']') {
            ++pos_;
            return JsonValue(std::move(arr));
        }
        while (true) {
            auto item = parse_value(depth + 1, err);
            if (!item) return std::nullopt;
            arr.push_back(std::move(*item));
            skip_ws();
            if (pos_ >= src_.size()) {
                if (err) *err = "Unterminated array";
                return std::nullopt;
            }
            if (src_[pos_] == ']') {
                ++pos_;
                return JsonValue(std::move(arr));
            }
            if (src_[pos_] != ',') {
                if (err) *err = "Expected ',' or ']' in array";
                return std::nullopt;
            }
            ++pos_;
        }
    }

    std::optional<JsonValue> parse_object(int depth, std::string* err) {
        ++pos_; // '{'
        JsonObject obj;
        skip_ws();
        if (pos_ < src_.size() && src_[pos_] == '}') {
            ++pos_;
            return JsonValue(std::move(obj));
        }
        while (true) {
            skip_ws();
            auto key = parse_string(err);
            if (!key) return std::nullopt;
            skip_ws();
            if (pos_ >= src_.size() || src_[pos_] != ':') {
                if (err) *err = "Expected ':' in object";
                return std::nullopt;
            }
            ++pos_;
            auto val = parse_value(depth + 1, err);
            if (!val) return std::nullopt;
            obj[*key] = std::move(*val);
            skip_ws();
            if (pos_ >= src_.size()) {
                if (err) *err = "Unterminated object";
                return std::nullopt;
            }
            if (src_[pos_] == '}') {
                ++pos_;
                return JsonValue(std::move(obj));
            }
            if (src_[pos_] != ',') {
                if (err) *err = "Expected ',' or '}' in object";
                return std::nullopt;
            }
            ++pos_;
        }
    }
};
} // namespace

JsonValue::Type JsonValue::type() const {
    if (std::holds_alternative<std::monostate>(data_)) return Type::Null;
    if (std::holds_alternative<bool>(data_)) return Type::Bool;
    if (std::holds_alternative<int64_t>(data_)) return Type::Int;
    if (std::holds_alternative<double>(data_)) return Type::Double;
    if (std::holds_alternative<std::string>(data_)) return Type::String;
    if (std::holds_alternative<JsonArray>(data_)) return Type::Array;
    return Type::Object;
}

bool JsonValue::as_bool(bool fallback) const {
    if (auto* p = std::get_if<bool>(&data_)) return *p;
    return fallback;
}

int64_t JsonValue::as_int(int64_t fallback) const {
    if (auto* p = std::get_if<int64_t>(&data_)) return *p;
    if (auto* p = std::get_if<double>(&data_)) return static_cast<int64_t>(*p);
    return fallback;
}

uint64_t JsonValue::as_uint64(uint64_t fallback) const {
    if (auto* p = std::get_if<int64_t>(&data_)) return *p >= 0 ? static_cast<uint64_t>(*p) : fallback;
    if (auto* p = std::get_if<double>(&data_)) return *p >= 0.0 ? static_cast<uint64_t>(*p) : fallback;
    return fallback;
}

double JsonValue::as_double(double fallback) const {
    if (auto* p = std::get_if<double>(&data_)) return *p;
    if (auto* p = std::get_if<int64_t>(&data_)) return static_cast<double>(*p);
    return fallback;
}

std::string JsonValue::as_string(const std::string& fallback) const {
    if (auto* p = std::get_if<std::string>(&data_)) return *p;
    return fallback;
}

const JsonArray& JsonValue::as_array() const {
    if (auto* p = std::get_if<JsonArray>(&data_)) return *p;
    return kEmptyArray;
}

JsonArray& JsonValue::as_array_mut() {
    if (!is_array()) data_ = JsonArray{};
    return std::get<JsonArray>(data_);
}

const JsonObject& JsonValue::as_object() const {
    if (auto* p = std::get_if<JsonObject>(&data_)) return *p;
    return kEmptyObject;
}

JsonObject& JsonValue::as_object_mut() {
    if (!is_object()) data_ = JsonObject{};
    return std::get<JsonObject>(data_);
}

bool JsonValue::contains(const std::string& key) const {
    if (auto* p = std::get_if<JsonObject>(&data_)) {
        return p->find(key) != p->end();
    }
    return false;
}

const JsonValue& JsonValue::get(const std::string& key) const {
    if (auto* p = std::get_if<JsonObject>(&data_)) {
        auto it = p->find(key);
        if (it != p->end()) return it->second;
    }
    return kNullValue;
}

void JsonValue::set(const std::string& key, JsonValue value) {
    as_object_mut()[key] = std::move(value);
}

void JsonValue::push_back(JsonValue value) {
    as_array_mut().push_back(std::move(value));
}

std::string JsonValue::dump(int indent) const {
    std::string out;
    dump_impl(out, indent, 0);
    return out;
}

void JsonValue::dump_impl(std::string& out, int indent, int depth) const {
    switch (type()) {
        case Type::Null:
            out += "null";
            break;
        case Type::Bool:
            out += as_bool() ? "true" : "false";
            break;
        case Type::Int:
            out += std::to_string(std::get<int64_t>(data_));
            break;
        case Type::Double: {
            double v = std::get<double>(data_);
            if (!std::isfinite(v)) {
                out += "null";
            } else {
                std::ostringstream oss;
                oss << v;
                out += oss.str();
            }
            break;
        }
        case Type::String:
            escape_string(out, std::get<std::string>(data_));
            break;
        case Type::Array: {
            const auto& arr = std::get<JsonArray>(data_);
            if (arr.empty()) {
                out += "[]";
                break;
            }
            out.push_back('[');
            for (size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) out.push_back(',');
                if (indent >= 0) {
                    out.push_back('\n');
                    out.append(static_cast<size_t>((depth + 1) * indent), ' ');
                }
                arr[i].dump_impl(out, indent, depth + 1);
            }
            if (indent >= 0) {
                out.push_back('\n');
                out.append(static_cast<size_t>(depth * indent), ' ');
            }
            out.push_back(']');
            break;
        }
        case Type::Object: {
            const auto& obj = std::get<JsonObject>(data_);
            if (obj.empty()) {
                out += "{}";
                break;
            }
            out.push_back('{');
            bool first = true;
            for (const auto& [k, v] : obj) {
                if (!first) out.push_back(',');
                first = false;
                if (indent >= 0) {
                    out.push_back('\n');
                    out.append(static_cast<size_t>((depth + 1) * indent), ' ');
                }
                escape_string(out, k);
                out.push_back(':');
                if (indent >= 0) out.push_back(' ');
                v.dump_impl(out, indent, depth + 1);
            }
            if (indent >= 0) {
                out.push_back('\n');
                out.append(static_cast<size_t>(depth * indent), ' ');
            }
            out.push_back('}');
            break;
        }
    }
}

std::optional<JsonValue> JsonValue::parse(const std::string& text, std::string* error_out) {
    Parser parser(text);
    return parser.parse(error_out);
}

} // namespace sdl
