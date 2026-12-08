#include "RpcCore/RpcJson.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <utility>

namespace AppsFlyerRpc {

JsonValue JsonValue::fromBool(bool value) {
    JsonValue v;
    v.type_ = Type::Bool;
    v.bool_ = value;
    return v;
}

JsonValue JsonValue::fromInt(int64_t value) {
    JsonValue v;
    v.type_ = Type::Integer;
    v.int_ = value;
    return v;
}

JsonValue JsonValue::fromDouble(double value) {
    JsonValue v;
    v.type_ = Type::Double;
    v.double_ = value;
    return v;
}

JsonValue JsonValue::fromString(std::string value) {
    JsonValue v;
    v.type_ = Type::String;
    v.string_ = std::move(value);
    return v;
}

JsonValue JsonValue::array() {
    JsonValue v;
    v.type_ = Type::Array;
    return v;
}

JsonValue JsonValue::object() {
    JsonValue v;
    v.type_ = Type::Object;
    return v;
}

int64_t JsonValue::asInt() const {
    if (type_ == Type::Double) {
        // Casting NaN, infinity or an out-of-range double to int64_t is undefined behaviour.
        if (!std::isfinite(double_)) {
            return 0;
        }
        // 2^63 is exact as a double; INT64_MAX is not, so compare against 2^63 with >=.
        constexpr double kTwoPow63 = 9223372036854775808.0;
        if (double_ >= kTwoPow63) {
            return std::numeric_limits<int64_t>::max();
        }
        if (double_ < -kTwoPow63) {
            return std::numeric_limits<int64_t>::min();
        }
        return static_cast<int64_t>(double_);
    }
    return int_;
}

double JsonValue::asDouble() const {
    if (type_ == Type::Integer) {
        return static_cast<double>(int_);
    }
    return double_;
}

void JsonValue::push(JsonValue value) {
    if (type_ != Type::Array) {
        return;
    }
    items_.push_back(std::move(value));
}

const JsonValue* JsonValue::find(const std::string& key) const {
    if (type_ != Type::Object) {
        return nullptr;
    }
    for (size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) {
            return &items_[i];
        }
    }
    return nullptr;
}

JsonValue* JsonValue::findMutable(const std::string& key) {
    return const_cast<JsonValue*>(static_cast<const JsonValue*>(this)->find(key));
}

void JsonValue::set(const std::string& key, JsonValue value) {
    if (type_ != Type::Object) {
        return;
    }
    if (JsonValue* existing = findMutable(key)) {
        *existing = std::move(value);
        return;
    }
    keys_.push_back(key);
    items_.push_back(std::move(value));
}

bool JsonValue::operator==(const JsonValue& other) const {
    if (isNumber() && other.isNumber()) {
        if (type_ == Type::Integer && other.type_ == Type::Integer) {
            return int_ == other.int_;
        }
        return asDouble() == other.asDouble();
    }
    if (type_ != other.type_) {
        return false;
    }
    switch (type_) {
    case Type::Null:
        return true;
    case Type::Bool:
        return bool_ == other.bool_;
    case Type::String:
        return string_ == other.string_;
    case Type::Array:
        return items_ == other.items_;
    case Type::Object:
        if (keys_.size() != other.keys_.size()) {
            return false;
        }
        for (size_t i = 0; i < keys_.size(); ++i) {
            const JsonValue* match = other.find(keys_[i]);
            if (match == nullptr || !(items_[i] == *match)) {
                return false;
            }
        }
        return true;
    default:
        return false;
    }
}

void appendJsonString(std::string& out, const std::string& value) {
    static const char kHex[] = "0123456789abcdef";
    out.push_back('"');
    for (const char ch : value) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out.push_back(kHex[c >> 4]);
                out.push_back(kHex[c & 0x0F]);
            } else {
                out.push_back(ch);
            }
        }
    }
    out.push_back('"');
}

namespace {

void appendDouble(std::string& out, double value) {
    if (!std::isfinite(value)) {
        out += "null";
        return;
    }
    // Shortest of %.15g / %.17g that round-trips, so 0.1 stays "0.1".
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.15g", value);
    if (std::strtod(buffer, nullptr) != value) {
        std::snprintf(buffer, sizeof(buffer), "%.17g", value);
    }
    out += buffer;
}

std::string unescapePointerToken(const std::string& token) {
    std::string out;
    out.reserve(token.size());
    for (size_t i = 0; i < token.size(); ++i) {
        if (token[i] == '~' && i + 1 < token.size()) {
            if (token[i + 1] == '0') {
                out.push_back('~');
                ++i;
                continue;
            }
            if (token[i + 1] == '1') {
                out.push_back('/');
                ++i;
                continue;
            }
        }
        out.push_back(token[i]);
    }
    return out;
}

// Splits "/a/b" into {"a","b"}. Returns false if the pointer is not "" and does not start with '/'.
bool splitPointer(const std::string& pointer, std::vector<std::string>& tokens) {
    tokens.clear();
    if (pointer.empty()) {
        return true;
    }
    if (pointer[0] != '/') {
        return false;
    }
    size_t start = 1;
    while (true) {
        const size_t slash = pointer.find('/', start);
        const std::string raw = pointer.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        tokens.push_back(unescapePointerToken(raw));
        if (slash == std::string::npos) {
            break;
        }
        start = slash + 1;
    }
    return true;
}

} // namespace

void JsonValue::writeTo(std::string& out) const {
    switch (type_) {
    case Type::Null:
        out += "null";
        break;
    case Type::Bool:
        out += bool_ ? "true" : "false";
        break;
    case Type::Integer:
        out += std::to_string(int_);
        break;
    case Type::Double:
        appendDouble(out, double_);
        break;
    case Type::String:
        appendJsonString(out, string_);
        break;
    case Type::Array:
        out.push_back('[');
        for (size_t i = 0; i < items_.size(); ++i) {
            if (i > 0) {
                out.push_back(',');
            }
            items_[i].writeTo(out);
        }
        out.push_back(']');
        break;
    case Type::Object:
        out.push_back('{');
        for (size_t i = 0; i < items_.size(); ++i) {
            if (i > 0) {
                out.push_back(',');
            }
            appendJsonString(out, keys_[i]);
            out.push_back(':');
            items_[i].writeTo(out);
        }
        out.push_back('}');
        break;
    }
}

std::string JsonValue::toJson() const {
    std::string out;
    writeTo(out);
    return out;
}

const JsonValue* resolvePointer(const JsonValue& root, const std::string& pointer) {
    std::vector<std::string> tokens;
    if (!splitPointer(pointer, tokens)) {
        return nullptr;
    }
    const JsonValue* current = &root;
    for (const std::string& token : tokens) {
        if (current->isObject()) {
            current = current->find(token);
        } else if (current->isArray()) {
            char* end = nullptr;
            const unsigned long index = std::strtoul(token.c_str(), &end, 10);
            if (token.empty() || end == nullptr || *end != '\0' || index >= current->size()) {
                return nullptr;
            }
            current = &current->at(index);
        } else {
            return nullptr;
        }
        if (current == nullptr) {
            return nullptr;
        }
    }
    return current;
}

bool setAtPointer(JsonValue& root, const std::string& pointer, JsonValue value) {
    std::vector<std::string> tokens;
    if (!splitPointer(pointer, tokens) || tokens.empty() || !root.isObject()) {
        return false;
    }
    JsonValue* current = &root;
    for (size_t i = 0; i + 1 < tokens.size(); ++i) {
        JsonValue* next = current->findMutable(tokens[i]);
        if (next == nullptr) {
            current->set(tokens[i], JsonValue::object());
            next = current->findMutable(tokens[i]);
        }
        if (next == nullptr || !next->isObject()) {
            return false;
        }
        current = next;
    }
    current->set(tokens.back(), std::move(value));
    return true;
}

} // namespace AppsFlyerRpc
