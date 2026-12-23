// Engine-agnostic model of the AppsFlyer plugins RPC schema.
// No output-language code here: emitters (src/emit_*) turn this model into source files.

#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <utility>
#include <vector>

namespace afcodegen {

// ordered_json keeps the schema's key order, so emitted fields follow the schema.
using Json = nlohmann::ordered_json;

enum class FieldKind {
    String,
    Bool,
    Integer,
    Number,
    StringArray,
    StringMap,  // object whose values are strings
    AnyObject,  // object with arbitrary JSON values
    Struct,     // object with declared properties (or a oneOf of such objects)
    Enum,       // string with an `enum` list
};

struct FieldModel {
    std::string name;
    FieldKind kind = FieldKind::String;
    bool required = false;
    bool nullable = false;
    bool hasDefault = false;
    Json defaultValue;
    std::string enumName;  // FieldKind::Enum
    int structIndex = -1;  // FieldKind::Struct, index into SchemaModel::structs

    // Decided rule: a field needs a presence flag unless it is required and not nullable,
    // or it has a schema default.
    bool needsPresenceFlag() const { return nullable || (!required && !hasDefault); }
};

struct StructModel {
    std::string method;     // owning schema method
    std::string fieldPath;  // "" for the method's params; otherwise the field name
    std::vector<FieldModel> fields;
};

struct EnumModel {
    std::string name;  // schema field name, e.g. "mediationNetwork"
    std::vector<std::string> values;
};

struct MappingModel {
    std::string target;  // wire JSON Pointer, e.g. "/transaction/purchaseType"
    std::string from;    // public field name
    std::string path;    // JSON Pointer inside `from`, or ""
    // Final schema-key -> wire-value map: the schema's valueMap, or a built-in transform.
    std::vector<std::pair<std::string, std::string>> valueMap;
    std::string transform;  // transform name from the schema, for reference
};

struct PlatformModel {
    bool available = false;
    std::string wireMethod;
    std::vector<MappingModel> mappings;
};

enum class ResultKind { None, String, NullableString, Boolean, Object };

struct CallbackModel {
    std::string name;
    std::string androidEvent;  // "" when not mapped
    std::string iosEvent;
};

enum class Visibility { Public, Internal, Hidden };

struct MethodModel {
    std::string name;
    Visibility visibility = Visibility::Public;
    PlatformModel android;
    PlatformModel ios;
    ResultKind result = ResultKind::None;
    std::vector<CallbackModel> callbacks;
    int paramsStruct = -1;   // -1 when the method has no parameters
    std::string unregisters;  // for unregister* methods: the matching register method

    bool isListener() const { return !callbacks.empty(); }
};

struct SchemaModel {
    std::string schemaVersion;
    std::string pluginId;
    // Public and internal methods, in schema order. Hidden methods are listed by name only.
    std::vector<MethodModel> methods;
    std::vector<std::string> hiddenMethods;
    std::vector<StructModel> structs;
    std::vector<EnumModel> enums;

    const StructModel* paramsOf(const MethodModel& method) const {
        return method.paramsStruct >= 0 ? &structs[static_cast<size_t>(method.paramsStruct)] : nullptr;
    }
    const EnumModel* findEnum(const std::string& name) const;
    std::vector<const MethodModel*> publicMethods() const;
};

// plugins[pluginId] if present, else plugins.default, else public.
// "internal" -> Internal, "none" -> Hidden, anything else -> Public.
Visibility visibilityFor(const Json& method, const std::string& pluginId);

// Builds the model for one plugin. Returns false and sets `error` on anything the
// emitters cannot represent, so unsupported schema changes fail loudly.
bool buildModel(const Json& schema, const std::string& pluginId, SchemaModel& out, std::string& error);

// Built-in transforms used when a mapping names a transform without a valueMap.
// Returns false for unknown transforms.
bool applyBuiltInTransform(const std::string& transform, const std::vector<std::string>& schemaKeys,
                           std::vector<std::pair<std::string, std::string>>& valueMap);

// "logEvent" -> "LogEvent".
std::string pascalCase(const std::string& name);

} // namespace afcodegen
