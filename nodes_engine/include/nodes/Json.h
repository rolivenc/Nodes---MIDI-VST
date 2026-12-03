#pragma once
// Minimal JSON reader (just enough for the profile files). Keeps object key order.
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nodes {

class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<JsonValue> array;
    std::vector<std::pair<std::string, JsonValue>> object;

    bool isObject() const { return type == Type::Object; }
    bool isArray() const { return type == Type::Array; }
    bool isNumber() const { return type == Type::Number; }

    /// Object member, or a static Null value if missing.
    const JsonValue& operator[](const std::string& key) const;
    const JsonValue& operator[](size_t i) const;
    bool has(const std::string& key) const;
    double num(double fallback = 0) const { return isNumber() ? number : fallback; }

    /// Parse; throws std::runtime_error with a position on bad input.
    static JsonValue parse(const std::string& text);
};

} // namespace nodes
