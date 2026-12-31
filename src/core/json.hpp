#pragma once

// Minimal JSON reader for the world-league schema. Supports objects, arrays,
// strings, numbers, true/false/null. No comments, no trailing commas.

#include <cctype>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace nhl94_world {
namespace json {

struct Value {
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Value> array;
    std::map<std::string, Value> object;

    bool is_null() const { return type == Type::Null; }
    bool is_bool() const { return type == Type::Bool; }
    bool is_number() const { return type == Type::Number; }
    bool is_string() const { return type == Type::String; }
    bool is_array() const { return type == Type::Array; }
    bool is_object() const { return type == Type::Object; }

    const Value* get(const std::string& key) const {
        if (!is_object()) {
            return nullptr;
        }
        auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
};

class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& message) : std::runtime_error(message) {}
};

inline void skip_ws(const std::string& text, std::size_t& i) {
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
    }
}

inline Value parse_value(const std::string& text, std::size_t& i);

inline std::string parse_string(const std::string& text, std::size_t& i) {
    if (i >= text.size() || text[i] != '"') {
        throw ParseError("expected string");
    }
    ++i;
    std::string out;
    while (i < text.size()) {
        const char c = text[i++];
        if (c == '"') {
            return out;
        }
        if (c == '\\') {
            if (i >= text.size()) {
                throw ParseError("unterminated escape");
            }
            const char e = text[i++];
            switch (e) {
                case '"':
                case '\\':
                case '/':
                    out.push_back(e);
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
                default:
                    throw ParseError("unsupported escape");
            }
        } else if (static_cast<unsigned char>(c) < 0x20) {
            throw ParseError("unescaped control character in string");
        } else {
            out.push_back(c);
        }
    }
    throw ParseError("unterminated string");
}

inline Value parse_number(const std::string& text, std::size_t& i) {
    const std::size_t start = i;
    if (text[i] == '-') {
        ++i;
    }
    if (i >= text.size() || !std::isdigit(static_cast<unsigned char>(text[i]))) {
        throw ParseError("invalid number");
    }
    if (text[i] == '0') {
        ++i;
    } else {
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
    }
    if (i < text.size() && text[i] == '.') {
        ++i;
        if (i >= text.size() || !std::isdigit(static_cast<unsigned char>(text[i]))) {
            throw ParseError("invalid fraction");
        }
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
    }
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
            ++i;
        }
        if (i >= text.size() || !std::isdigit(static_cast<unsigned char>(text[i]))) {
            throw ParseError("invalid exponent");
        }
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
    }
    Value v;
    v.type = Value::Type::Number;
    v.number = std::stod(text.substr(start, i - start));
    return v;
}

inline Value parse_array(const std::string& text, std::size_t& i) {
    ++i;  // '['
    Value v;
    v.type = Value::Type::Array;
    skip_ws(text, i);
    if (i < text.size() && text[i] == ']') {
        ++i;
        return v;
    }
    while (true) {
        v.array.push_back(parse_value(text, i));
        skip_ws(text, i);
        if (i < text.size() && text[i] == ',') {
            ++i;
            skip_ws(text, i);
            continue;
        }
        if (i < text.size() && text[i] == ']') {
            ++i;
            return v;
        }
        throw ParseError("expected ',' or ']' in array");
    }
}

inline Value parse_object(const std::string& text, std::size_t& i) {
    ++i;  // '{'
    Value v;
    v.type = Value::Type::Object;
    skip_ws(text, i);
    if (i < text.size() && text[i] == '}') {
        ++i;
        return v;
    }
    while (true) {
        skip_ws(text, i);
        const std::string key = parse_string(text, i);
        skip_ws(text, i);
        if (i >= text.size() || text[i] != ':') {
            throw ParseError("expected ':' after object key");
        }
        ++i;
        v.object.emplace(key, parse_value(text, i));
        skip_ws(text, i);
        if (i < text.size() && text[i] == ',') {
            ++i;
            continue;
        }
        if (i < text.size() && text[i] == '}') {
            ++i;
            return v;
        }
        throw ParseError("expected ',' or '}' in object");
    }
}

inline Value parse_value(const std::string& text, std::size_t& i) {
    skip_ws(text, i);
    if (i >= text.size()) {
        throw ParseError("unexpected end of JSON");
    }
    const char c = text[i];
    if (c == '{') {
        return parse_object(text, i);
    }
    if (c == '[') {
        return parse_array(text, i);
    }
    if (c == '"') {
        Value v;
        v.type = Value::Type::String;
        v.string = parse_string(text, i);
        return v;
    }
    if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
        return parse_number(text, i);
    }
    if (text.compare(i, 4, "true") == 0) {
        i += 4;
        Value v;
        v.type = Value::Type::Bool;
        v.boolean = true;
        return v;
    }
    if (text.compare(i, 5, "false") == 0) {
        i += 5;
        Value v;
        v.type = Value::Type::Bool;
        v.boolean = false;
        return v;
    }
    if (text.compare(i, 4, "null") == 0) {
        i += 4;
        return Value{};
    }
    throw ParseError(std::string("unexpected character '") + c + "'");
}

inline Value parse(const std::string& text) {
    std::size_t i = 0;
    Value v = parse_value(text, i);
    skip_ws(text, i);
    if (i != text.size()) {
        throw ParseError("trailing data after JSON value");
    }
    return v;
}

}  // namespace json
}  // namespace nhl94_world
