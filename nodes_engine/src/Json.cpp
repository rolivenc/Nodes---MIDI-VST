#include "nodes/Json.h"
#include <cctype>
#include <cstdlib>
#include <stdexcept>

namespace nodes {

static const JsonValue kNull{};

const JsonValue& JsonValue::operator[](const std::string& key) const {
    if (type == Type::Object)
        for (auto& kv : object) if (kv.first == key) return kv.second;
    return kNull;
}
const JsonValue& JsonValue::operator[](size_t i) const {
    if (type == Type::Array && i < array.size()) return array[i];
    return kNull;
}
bool JsonValue::has(const std::string& key) const {
    if (type != Type::Object) return false;
    for (auto& kv : object) if (kv.first == key) return true;
    return false;
}

namespace {
struct Parser {
    const std::string& s;
    size_t p = 0;

    [[noreturn]] void fail(const char* what) {
        throw std::runtime_error(std::string("JSON: ") + what + " at offset " + std::to_string(p));
    }
    void ws() { while (p < s.size() && std::isspace((unsigned char)s[p])) ++p; }
    bool lit(const char* w) {
        size_t n = 0; while (w[n]) ++n;
        if (s.compare(p, n, w) == 0) { p += n; return true; }
        return false;
    }

    static void putUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) out += char(cp);
        else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
        else { out += char(0xF0 | (cp >> 18)); out += char(0x80 | ((cp >> 12) & 0x3F)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
    }

    std::string str() {
        if (s[p] != '"') fail("expected string");
        ++p;
        std::string out;
        while (p < s.size() && s[p] != '"') {
            char c = s[p++];
            if (c != '\\') { out += c; continue; }
            if (p >= s.size()) fail("bad escape");
            char e = s[p++];
            switch (e) {
                case '"': out += '"'; break;  case '\\': out += '\\'; break; case '/': out += '/'; break;
                case 'b': out += '\b'; break; case 'f': out += '\f'; break;  case 'n': out += '\n'; break;
                case 'r': out += '\r'; break; case 't': out += '\t'; break;
                case 'u': {
                    if (p + 4 > s.size()) fail("bad \\u");
                    unsigned cp = unsigned(std::strtoul(s.substr(p, 4).c_str(), nullptr, 16));
                    p += 4;
                    if (cp >= 0xD800 && cp < 0xDC00 && s.compare(p, 2, "\\u") == 0) {
                        unsigned lo = unsigned(std::strtoul(s.substr(p + 2, 4).c_str(), nullptr, 16));
                        p += 6;
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    putUtf8(out, cp);
                    break;
                }
                default: fail("bad escape");
            }
        }
        if (p >= s.size()) fail("unterminated string");
        ++p;
        return out;
    }

    JsonValue value() {
        ws();
        if (p >= s.size()) fail("unexpected end");
        JsonValue v;
        char c = s[p];
        if (c == '{') {
            v.type = JsonValue::Type::Object; ++p; ws();
            if (s[p] == '}') { ++p; return v; }
            for (;;) {
                ws(); std::string k = str(); ws();
                if (s[p] != ':') fail("expected ':'");
                ++p;
                v.object.emplace_back(std::move(k), value());
                ws();
                if (s[p] == ',') { ++p; continue; }
                if (s[p] == '}') { ++p; break; }
                fail("expected ',' or '}'");
            }
        } else if (c == '[') {
            v.type = JsonValue::Type::Array; ++p; ws();
            if (s[p] == ']') { ++p; return v; }
            for (;;) {
                v.array.push_back(value()); ws();
                if (s[p] == ',') { ++p; continue; }
                if (s[p] == ']') { ++p; break; }
                fail("expected ',' or ']'");
            }
        } else if (c == '"') {
            v.type = JsonValue::Type::String; v.string = str();
        } else if (lit("true")) { v.type = JsonValue::Type::Bool; v.boolean = true; }
        else if (lit("false")) { v.type = JsonValue::Type::Bool; v.boolean = false; }
        else if (lit("null")) { v.type = JsonValue::Type::Null; }
        else if (c == '-' || std::isdigit((unsigned char)c)) {
            const char* begin = s.c_str() + p;
            char* end = nullptr;
            v.type = JsonValue::Type::Number;
            v.number = std::strtod(begin, &end);
            p += size_t(end - begin);
        } else fail("unexpected character");
        return v;
    }
};
} // namespace

JsonValue JsonValue::parse(const std::string& text) {
    Parser ps{text};
    JsonValue v = ps.value();
    ps.ws();
    if (ps.p != text.size()) ps.fail("trailing characters");
    return v;
}

} // namespace nodes
