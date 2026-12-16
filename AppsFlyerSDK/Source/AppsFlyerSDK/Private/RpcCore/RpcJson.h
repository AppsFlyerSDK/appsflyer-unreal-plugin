// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace AppsFlyerRpc {

// A JSON value. Objects keep insertion order so that encoded requests are deterministic.
// Parsing is not done here: the engine injects an IJsonCodec (see RpcInterfaces.h).
class JsonValue {
public:
    enum class Type { Null, Bool, Integer, Double, String, Array, Object };

    JsonValue() = default;

    static JsonValue null() { return JsonValue(); }
    static JsonValue fromBool(bool value);
    static JsonValue fromInt(int64_t value);
    static JsonValue fromDouble(double value);
    static JsonValue fromString(std::string value);
    static JsonValue array();
    static JsonValue object();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Integer || type_ == Type::Double; }
    bool isInteger() const { return type_ == Type::Integer; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool() const { return bool_; }
    int64_t asInt() const;
    double asDouble() const;
    const std::string& asString() const { return string_; }

    // Arrays and objects. size() is 0 for scalars.
    size_t size() const { return items_.size(); }
    const JsonValue& at(size_t index) const { return items_[index]; }
    const std::string& keyAt(size_t index) const { return keys_[index]; }
    void push(JsonValue value);

    // Objects. set() replaces an existing key in place.
    const JsonValue* find(const std::string& key) const;
    JsonValue* findMutable(const std::string& key);
    void set(const std::string& key, JsonValue value);

    // Compact JSON text. Non-finite doubles are written as null.
    std::string toJson() const;

    bool operator==(const JsonValue& other) const;
    bool operator!=(const JsonValue& other) const { return !(*this == other); }

private:
    void writeTo(std::string& out) const;

    Type type_ = Type::Null;
    bool bool_ = false;
    int64_t int_ = 0;
    double double_ = 0.0;
    std::string string_;
    std::vector<std::string> keys_;  // object keys, parallel to items_
    std::vector<JsonValue> items_;   // array items or object values
};

// Appends `value` to `out` as a quoted JSON string. Input is UTF-8 and is passed through;
// quotes, backslashes and control characters are escaped.
void appendJsonString(std::string& out, const std::string& value);

// RFC 6901 JSON Pointer lookup ("" is the root). Returns nullptr when any step is missing.
const JsonValue* resolvePointer(const JsonValue& root, const std::string& pointer);

// Sets the value at an object-only JSON Pointer, creating intermediate objects.
// Returns false if the pointer is empty or a step is not an object.
bool setAtPointer(JsonValue& root, const std::string& pointer, JsonValue value);

} // namespace AppsFlyerRpc
