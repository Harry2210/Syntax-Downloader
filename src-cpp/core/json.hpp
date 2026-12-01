#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace sdl {

class JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

class JsonValue {
public:
    enum class Type { Null, Bool, Int, Double, String, Array, Object };

    JsonValue() : data_(std::monostate{}) {}
    JsonValue(std::nullptr_t) : data_(std::monostate{}) {}
    JsonValue(bool b) : data_(b) {}
    JsonValue(int i) : data_(static_cast<int64_t>(i)) {}
    JsonValue(int64_t i) : data_(i) {}
    JsonValue(uint64_t i) : data_(static_cast<int64_t>(i)) {}
    JsonValue(double d) : data_(d) {}
    JsonValue(const char* s) : data_(std::string(s ? s : "")) {}
    JsonValue(std::string s) : data_(std::move(s)) {}
    JsonValue(JsonArray arr) : data_(std::move(arr)) {}
    JsonValue(JsonObject obj) : data_(std::move(obj)) {}

    static JsonValue object() { return JsonValue(JsonObject{}); }
    static JsonValue array() { return JsonValue(JsonArray{}); }

    Type type() const;
    bool is_null() const { return type() == Type::Null; }
    bool is_bool() const { return type() == Type::Bool; }
    bool is_int() const { return type() == Type::Int; }
    bool is_number() const { return type() == Type::Int || type() == Type::Double; }
    bool is_string() const { return type() == Type::String; }
    bool is_array() const { return type() == Type::Array; }
    bool is_object() const { return type() == Type::Object; }

    bool as_bool(bool fallback = false) const;
    int64_t as_int(int64_t fallback = 0) const;
    uint64_t as_uint64(uint64_t fallback = 0) const;
    double as_double(double fallback = 0.0) const;
    std::string as_string(const std::string& fallback = "") const;

    const JsonArray& as_array() const;
    JsonArray& as_array_mut();
    const JsonObject& as_object() const;
    JsonObject& as_object_mut();

    bool contains(const std::string& key) const;
    const JsonValue& get(const std::string& key) const;
    void set(const std::string& key, JsonValue value);
    void push_back(JsonValue value);

    std::string dump(int indent = -1) const;
    static std::optional<JsonValue> parse(const std::string& text, std::string* error_out = nullptr);

private:
    using Variant = std::variant<std::monostate, bool, int64_t, double, std::string, JsonArray, JsonObject>;
    Variant data_;

    void dump_impl(std::string& out, int indent, int depth) const;
};

} // namespace sdl
