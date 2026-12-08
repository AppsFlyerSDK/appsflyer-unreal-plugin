#include "model/schema_model.hpp"

#include <algorithm>
#include <cctype>
#include <set>

namespace afcodegen {

std::string pascalCase(const std::string& name) {
    std::string out = name;
    if (!out.empty()) {
        out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    }
    return out;
}

const EnumModel* SchemaModel::findEnum(const std::string& name) const {
    for (const auto& e : enums) {
        if (e.name == name) {
            return &e;
        }
    }
    return nullptr;
}

std::vector<const MethodModel*> SchemaModel::publicMethods() const {
    std::vector<const MethodModel*> out;
    for (const auto& m : methods) {
        if (m.visibility == Visibility::Public) {
            out.push_back(&m);
        }
    }
    return out;
}

Visibility visibilityFor(const Json& method, const std::string& pluginId) {
    std::string value = "public";
    if (method.contains("plugins") && method.at("plugins").is_object()) {
        const auto& plugins = method.at("plugins");
        if (plugins.contains(pluginId) && plugins.at(pluginId).is_string()) {
            value = plugins.at(pluginId).get<std::string>();
        } else if (plugins.contains("default") && plugins.at("default").is_string()) {
            value = plugins.at("default").get<std::string>();
        }
    }
    if (value == "internal") {
        return Visibility::Internal;
    }
    if (value == "none") {
        return Visibility::Hidden;
    }
    return Visibility::Public;
}

bool applyBuiltInTransform(const std::string& transform, const std::vector<std::string>& schemaKeys,
                           std::vector<std::pair<std::string, std::string>>& valueMap) {
    valueMap.clear();
    if (transform == "androidLogLevel") {
        // "verbose" -> "VERBOSE"
        for (const auto& key : schemaKeys) {
            std::string upper = key;
            std::transform(upper.begin(), upper.end(), upper.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            valueMap.emplace_back(key, upper);
        }
        return true;
    }
    if (transform == "androidPurchaseType") {
        // "oneTimePurchase" -> "one_time_purchase"
        for (const auto& key : schemaKeys) {
            std::string snake;
            for (const char ch : key) {
                const unsigned char c = static_cast<unsigned char>(ch);
                if (std::isupper(c)) {
                    snake.push_back('_');
                    snake.push_back(static_cast<char>(std::tolower(c)));
                } else {
                    snake.push_back(ch);
                }
            }
            valueMap.emplace_back(key, snake);
        }
        return true;
    }
    if (transform == "iosPurchaseType") {
        for (const auto& key : schemaKeys) {
            valueMap.emplace_back(key, key);
        }
        return true;
    }
    return false;
}

namespace {

struct Context {
    SchemaModel& model;
    std::string method;
    std::string& error;

    bool fail(const std::string& message) {
        error = method + ": " + message;
        return false;
    }
};

bool isIdentifier(const std::string& value) {
    if (value.empty() || std::isdigit(static_cast<unsigned char>(value[0]))) {
        return false;
    }
    return std::all_of(value.begin(), value.end(),
                       [](unsigned char c) { return std::isalnum(c) || c == '_'; });
}

bool registerEnum(Context& ctx, const std::string& name, const Json& values) {
    EnumModel candidate;
    candidate.name = name;
    for (const auto& v : values) {
        if (!v.is_string() || !isIdentifier(v.get<std::string>())) {
            return ctx.fail("enum " + name + " has a value that is not an identifier");
        }
        candidate.values.push_back(v.get<std::string>());
    }
    if (const EnumModel* existing = ctx.model.findEnum(name)) {
        if (existing->values != candidate.values) {
            return ctx.fail("enum " + name + " is declared twice with different values");
        }
        return true;
    }
    ctx.model.enums.push_back(std::move(candidate));
    return true;
}

bool parseStruct(Context& ctx, const std::string& fieldPath, const std::vector<const Json*>& variants, int& index);

bool parseField(Context& ctx, const std::string& name, const Json& prop, bool required, FieldModel& out) {
    out = FieldModel();
    out.name = name;
    out.required = required;
    if (!isIdentifier(name)) {
        return ctx.fail("field name \"" + name + "\" is not an identifier");
    }
    if (prop.contains("default")) {
        out.hasDefault = true;
        out.defaultValue = prop.at("default");
    }

    if (prop.contains("oneOf")) {
        const auto& variants = prop.at("oneOf");
        bool allObjects = !variants.empty();
        for (const auto& v : variants) {
            allObjects = allObjects && v.value("type", "") == "object" && v.contains("properties");
        }
        if (allObjects) {
            std::vector<const Json*> list;
            for (const auto& v : variants) {
                list.push_back(&v);
            }
            out.kind = FieldKind::Struct;
            return parseStruct(ctx, name, list, out.structIndex);
        }
        std::set<std::string> types;
        for (const auto& v : variants) {
            types.insert(v.value("type", ""));
        }
        if (types.count("string")) {
            out.kind = FieldKind::String;
        } else if (types.count("integer")) {
            out.kind = FieldKind::Integer;
        } else if (types.count("number")) {
            out.kind = FieldKind::Number;
        } else {
            return ctx.fail("unsupported oneOf in field " + name);
        }
        return true;
    }

    std::string base;
    if (prop.contains("type") && prop.at("type").is_string()) {
        base = prop.at("type").get<std::string>();
    } else if (prop.contains("type") && prop.at("type").is_array()) {
        std::vector<std::string> nonNull;
        for (const auto& t : prop.at("type")) {
            if (t == "null") {
                out.nullable = true;
            } else if (t.is_string()) {
                nonNull.push_back(t.get<std::string>());
            }
        }
        if (nonNull.size() != 1) {
            return ctx.fail("field " + name + " has an unsupported union type");
        }
        base = nonNull.front();
    } else {
        return ctx.fail("field " + name + " has no type");
    }

    if (base == "string") {
        if (prop.contains("enum")) {
            out.kind = FieldKind::Enum;
            out.enumName = name;
            return registerEnum(ctx, name, prop.at("enum"));
        }
        out.kind = FieldKind::String;
    } else if (base == "boolean") {
        out.kind = FieldKind::Bool;
    } else if (base == "integer") {
        out.kind = FieldKind::Integer;
    } else if (base == "number") {
        out.kind = FieldKind::Number;
    } else if (base == "array") {
        if (!prop.contains("items") || prop.at("items").value("type", "") != "string") {
            return ctx.fail("array field " + name + " must have string items");
        }
        out.kind = FieldKind::StringArray;
    } else if (base == "object") {
        if (prop.contains("properties")) {
            out.kind = FieldKind::Struct;
            return parseStruct(ctx, name, {&prop}, out.structIndex);
        }
        const Json additional = prop.contains("additionalProperties") ? prop.at("additionalProperties") : Json(true);
        if (additional.is_object() && additional.value("type", "") == "string") {
            out.kind = FieldKind::StringMap;
        } else if (additional.is_boolean() && additional.get<bool>()) {
            out.kind = FieldKind::AnyObject;
        } else {
            return ctx.fail("object field " + name + " has neither properties nor open values");
        }
    } else {
        return ctx.fail("field " + name + " has unsupported type " + base);
    }
    return true;
}

// Builds one struct from one object schema, or merges a oneOf of object schemas.
// In a merged struct a field is required if any variant requires it: the per-platform
// mappings pick the fields each platform needs.
bool parseStruct(Context& ctx, const std::string& fieldPath, const std::vector<const Json*>& variants, int& index) {
    StructModel model;
    model.method = ctx.method;
    model.fieldPath = fieldPath;
    for (const Json* variant : variants) {
        std::set<std::string> required;
        if (variant->contains("required")) {
            for (const auto& r : variant->at("required")) {
                required.insert(r.get<std::string>());
            }
        }
        if (!variant->contains("properties")) {
            continue;
        }
        for (const auto& item : variant->at("properties").items()) {
            FieldModel field;
            if (!parseField(ctx, item.key(), item.value(), required.count(item.key()) > 0, field)) {
                return false;
            }
            auto existing = std::find_if(model.fields.begin(), model.fields.end(),
                                         [&](const FieldModel& f) { return f.name == field.name; });
            if (existing == model.fields.end()) {
                model.fields.push_back(std::move(field));
            } else {
                if (existing->kind != field.kind || existing->enumName != field.enumName) {
                    return ctx.fail("oneOf variants disagree on the type of " + field.name);
                }
                existing->required = existing->required || field.required;
            }
        }
    }
    ctx.model.structs.push_back(std::move(model));
    index = static_cast<int>(ctx.model.structs.size() - 1);
    return true;
}

// Schema keys of the value a mapping reads, when that value is an enum.
const EnumModel* sourceEnum(const SchemaModel& model, const StructModel* params, const MappingModel& mapping) {
    if (params == nullptr) {
        return nullptr;
    }
    const StructModel* scope = params;
    std::string name = mapping.from;
    if (!mapping.path.empty()) {
        const auto field = std::find_if(scope->fields.begin(), scope->fields.end(),
                                        [&](const FieldModel& f) { return f.name == mapping.from; });
        if (field == scope->fields.end() || field->kind != FieldKind::Struct) {
            return nullptr;
        }
        scope = &model.structs[static_cast<size_t>(field->structIndex)];
        name = mapping.path.substr(1);
    }
    const auto field =
        std::find_if(scope->fields.begin(), scope->fields.end(), [&](const FieldModel& f) { return f.name == name; });
    if (field == scope->fields.end() || field->kind != FieldKind::Enum) {
        return nullptr;
    }
    return model.findEnum(field->enumName);
}

bool hasField(const SchemaModel& model, const StructModel* params, const std::string& from, const std::string& path) {
    if (params == nullptr) {
        return false;
    }
    const auto field = std::find_if(params->fields.begin(), params->fields.end(),
                                    [&](const FieldModel& f) { return f.name == from; });
    if (field == params->fields.end()) {
        return false;
    }
    if (path.empty()) {
        return true;
    }
    if (field->kind != FieldKind::Struct || path.size() < 2 || path[0] != '/' ||
        path.find('/', 1) != std::string::npos) {
        return false;
    }
    const StructModel& nested = model.structs[static_cast<size_t>(field->structIndex)];
    const std::string inner = path.substr(1);
    return std::any_of(nested.fields.begin(), nested.fields.end(),
                       [&](const FieldModel& f) { return f.name == inner; });
}

bool parsePlatform(Context& ctx, const Json& method, const char* platform, int paramsStruct, PlatformModel& out) {
    out = PlatformModel();
    const Json rpc = method.value("rpc", Json::object());
    if (!rpc.contains(platform) || !rpc.at(platform).is_object()) {
        return true;
    }
    out.available = true;
    out.wireMethod = rpc.at(platform).value("method", "");
    if (out.wireMethod.empty()) {
        return ctx.fail(std::string("rpc.") + platform + " has no method name");
    }

    const Json mappings = method.value("mappings", Json::object());
    if (!mappings.contains(platform) || !mappings.at(platform).is_object()) {
        return true;
    }
    const StructModel* params =
        paramsStruct >= 0 ? &ctx.model.structs[static_cast<size_t>(paramsStruct)] : nullptr;
    for (const auto& item : mappings.at(platform).items()) {
        const Json& entry = item.value();
        MappingModel mapping;
        mapping.target = item.key();
        mapping.from = entry.value("from", "");
        mapping.path = entry.value("path", "");
        mapping.transform = entry.value("transform", "");
        if (mapping.target.empty() || mapping.target[0] != '/') {
            return ctx.fail(std::string("mapping target \"") + mapping.target + "\" is not a JSON Pointer");
        }
        if (!hasField(ctx.model, params, mapping.from, mapping.path)) {
            return ctx.fail(std::string(platform) + " mapping " + mapping.target + " reads unknown field " +
                            mapping.from + mapping.path);
        }
        const EnumModel* domain = sourceEnum(ctx.model, params, mapping);
        if (entry.contains("valueMap")) {
            for (const auto& kv : entry.at("valueMap").items()) {
                if (!kv.value().is_string()) {
                    return ctx.fail("valueMap for " + mapping.target + " has a non-string value");
                }
                mapping.valueMap.emplace_back(kv.key(), kv.value().get<std::string>());
            }
        } else if (!mapping.transform.empty()) {
            if (domain == nullptr) {
                return ctx.fail("transform " + mapping.transform + " needs an enum source");
            }
            if (!applyBuiltInTransform(mapping.transform, domain->values, mapping.valueMap)) {
                return ctx.fail("unknown transform " + mapping.transform + " with no valueMap");
            }
        }
        if (domain != nullptr && !mapping.valueMap.empty()) {
            for (const auto& key : domain->values) {
                const bool mapped = std::any_of(mapping.valueMap.begin(), mapping.valueMap.end(),
                                                [&](const auto& kv) { return kv.first == key; });
                if (!mapped) {
                    return ctx.fail(std::string(platform) + " value map for " + mapping.target + " misses " + key);
                }
            }
        }
        out.mappings.push_back(std::move(mapping));
    }
    return true;
}

bool parseResult(Context& ctx, const Json& publicApi, ResultKind& out) {
    out = ResultKind::None;
    if (!publicApi.contains("result")) {
        return true;
    }
    const Json type = publicApi.at("result").value("type", Json("null"));
    if (type == "null") {
        out = ResultKind::None;
    } else if (type == "string") {
        out = ResultKind::String;
    } else if (type == Json::array({"string", "null"}) || type == Json::array({"null", "string"})) {
        out = ResultKind::NullableString;
    } else if (type == "boolean") {
        out = ResultKind::Boolean;
    } else if (type == "object") {
        out = ResultKind::Object;
    } else {
        return ctx.fail("unsupported result type " + type.dump());
    }
    return true;
}

} // namespace

bool buildModel(const Json& schema, const std::string& pluginId, SchemaModel& out, std::string& error) {
    out = SchemaModel();
    out.pluginId = pluginId;
    out.schemaVersion = schema.value("schemaVersion", "");
    if (out.schemaVersion.empty()) {
        error = "schema has no schemaVersion";
        return false;
    }
    if (!schema.contains("methods") || !schema.at("methods").is_array()) {
        error = "schema has no methods array";
        return false;
    }

    std::set<std::string> allNames;
    for (const auto& m : schema.at("methods")) {
        allNames.insert(m.value("name", ""));
    }

    for (const auto& m : schema.at("methods")) {
        MethodModel method;
        method.name = m.value("name", "");
        Context ctx{out, method.name, error};
        if (!isIdentifier(method.name)) {
            error = "method with an invalid name: " + m.dump().substr(0, 80);
            return false;
        }
        method.visibility = visibilityFor(m, pluginId);
        if (method.visibility == Visibility::Hidden) {
            out.hiddenMethods.push_back(method.name);
            continue;
        }
        if (!m.contains("publicApi") || !m.at("publicApi").is_object()) {
            return ctx.fail("missing publicApi");
        }
        const Json& api = m.at("publicApi");

        const Json params = api.value("parameters", Json::object());
        if (params.contains("properties") && !params.at("properties").empty()) {
            if (!parseStruct(ctx, "", {&params}, method.paramsStruct)) {
                return false;
            }
        }
        if (!parsePlatform(ctx, m, "android", method.paramsStruct, method.android) ||
            !parsePlatform(ctx, m, "ios", method.paramsStruct, method.ios)) {
            return false;
        }
        if (!method.android.available && !method.ios.available) {
            out.hiddenMethods.push_back(method.name);  // nothing to call on mobile
            continue;
        }
        if (!parseResult(ctx, api, method.result)) {
            return false;
        }

        if (api.contains("callbacks") && api.at("callbacks").is_object()) {
            const Json callbackMappings = m.value("callbackMappings", Json::object());
            for (const auto& cb : api.at("callbacks").items()) {
                CallbackModel callback;
                callback.name = cb.key();
                if (!isIdentifier(callback.name)) {
                    return ctx.fail("callback name \"" + callback.name + "\" is not an identifier");
                }
                if (callbackMappings.contains("android")) {
                    callback.androidEvent = callbackMappings.at("android").value(callback.name, "");
                }
                if (callbackMappings.contains("ios")) {
                    callback.iosEvent = callbackMappings.at("ios").value(callback.name, "");
                }
                method.callbacks.push_back(std::move(callback));
            }
        }

        const std::string prefix = "unregister";
        if (method.name.compare(0, prefix.size(), prefix) == 0) {
            const std::string registerName = "register" + method.name.substr(prefix.size());
            if (allNames.count(registerName)) {
                method.unregisters = registerName;
            }
        }
        out.methods.push_back(std::move(method));
    }
    return true;
}

} // namespace afcodegen
