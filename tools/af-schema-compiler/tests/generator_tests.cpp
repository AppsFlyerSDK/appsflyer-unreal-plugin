// Generator tests T-GEN-02 .. T-GEN-13 (internal-docs/sdk7-rpc-migration/phase-1-test-plan.md).
// Usage: af-schema-compiler-tests <repo-root>. Exits non-zero when any check fails.
// Tests that run the full compiler use temp repo roots and temp output roots only.

#include "app/compiler_app.hpp"
#include "emit_unreal/unreal_emitter.hpp"
#include "model/schema_model.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace afcodegen;

namespace {

int gFailures = 0;
int gTestFailures = 0;
fs::path gRepoRoot;
fs::path gTempRoot;

void reportFailure(const char* file, int line, const std::string& message) {
    ++gFailures;
    ++gTestFailures;
    std::cerr << "    FAIL " << fs::path(file).filename().string() << ":" << line << ": " << message << "\n";
}

#define CHECK(cond)                                         \
    do {                                                    \
        if (!(cond)) {                                      \
            reportFailure(__FILE__, __LINE__, #cond);       \
        }                                                   \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                   \
    do {                                                                                             \
        const auto& checkActual_ = (actual);                                                         \
        const auto& checkExpected_ = (expected);                                                     \
        if (!(checkActual_ == checkExpected_)) {                                                     \
            std::ostringstream checkMessage_;                                                        \
            checkMessage_ << #actual << " == " << #expected << " (got " << checkActual_ << ", want " \
                          << checkExpected_ << ")";                                                  \
            reportFailure(__FILE__, __LINE__, checkMessage_.str());                                  \
        }                                                                                            \
    } while (0)

// Fails the check with a message and returns from the test when `cond` is false.
#define REQUIRE(cond)                                       \
    do {                                                    \
        if (!(cond)) {                                      \
            reportFailure(__FILE__, __LINE__, #cond);       \
            return;                                         \
        }                                                   \
    } while (0)

#define CHECK_CONTAINS(haystack, needle)                                                           \
    do {                                                                                           \
        if ((haystack).find(needle) == std::string::npos) {                                        \
            reportFailure(__FILE__, __LINE__, std::string(#haystack " contains ") + (needle));     \
        }                                                                                          \
    } while (0)

#define CHECK_NOT_CONTAINS(haystack, needle)                                                       \
    do {                                                                                           \
        if ((haystack).find(needle) != std::string::npos) {                                        \
            reportFailure(__FILE__, __LINE__, std::string(#haystack " does not contain ") + (needle)); \
        }                                                                                          \
    } while (0)

// ----- helpers -------------------------------------------------------------

using ValueMap = std::vector<std::pair<std::string, std::string>>;

std::string readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

void writeFile(const fs::path& path, const std::string& content) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
}

fs::path newTempDir(const std::string& label) {
    static int counter = 0;
    const fs::path dir = gTempRoot / (label + "-" + std::to_string(++counter));
    fs::create_directories(dir);
    return dir;
}

Json realSchema() {
    return Json::parse(readFile(gRepoRoot / "schema/appsflyer-plugins-rpc-schema.json"));
}

bool buildRealModel(SchemaModel& model) {
    std::string error;
    if (!buildModel(realSchema(), "unreal", model, error)) {
        std::cerr << "    buildModel failed: " << error << "\n";
        return false;
    }
    return true;
}

bool emitFiles(const SchemaModel& model, const UnrealEmitOptions& options, std::vector<EmittedFile>& files) {
    std::string error;
    if (!emitUnreal(model, options, files, error)) {
        std::cerr << "    emitUnreal failed: " << error << "\n";
        return false;
    }
    return true;
}

UnrealEmitOptions defaultOptions() {
    UnrealEmitOptions options;
    options.pluginVersion = "7.0.0";
    return options;
}

// Content of the emitted file whose path ends with `name`, "" when missing.
std::string fileNamed(const std::vector<EmittedFile>& files, const std::string& name) {
    for (const auto& f : files) {
        if (fs::path(f.path).filename().string() == name) {
            return f.content;
        }
    }
    return {};
}

const MethodModel* findMethod(const SchemaModel& model, const std::string& name) {
    for (const auto& m : model.methods) {
        if (m.name == name) {
            return &m;
        }
    }
    return nullptr;
}

const MappingModel* findMapping(const PlatformModel& platform, const std::string& target) {
    for (const auto& mp : platform.mappings) {
        if (mp.target == target) {
            return &mp;
        }
    }
    return nullptr;
}

const FieldModel* findField(const StructModel& s, const std::string& name) {
    for (const auto& f : s.fields) {
        if (f.name == name) {
            return &f;
        }
    }
    return nullptr;
}

const StructModel* findStruct(const SchemaModel& model, const std::string& method, const std::string& fieldPath) {
    for (const auto& s : model.structs) {
        if (s.method == method && s.fieldPath == fieldPath) {
            return &s;
        }
    }
    return nullptr;
}

std::string lookup(const ValueMap& map, const std::string& key) {
    for (const auto& kv : map) {
        if (kv.first == key) {
            return kv.second;
        }
    }
    return "<missing>";
}

ValueMap schemaValueMap(const Json& schema, const std::string& method, const std::string& platform,
                        const std::string& target) {
    ValueMap out;
    for (const auto& m : schema.at("methods")) {
        if (m.value("name", "") == method) {
            for (const auto& kv : m.at("mappings").at(platform).at(target).at("valueMap").items()) {
                out.emplace_back(kv.key(), kv.value().get<std::string>());
            }
        }
    }
    return out;
}

// All `const ValueMapEntry <prefix>...[] = { ... };` blocks of the method table, concatenated.
std::string valueMapBlocks(const std::string& table, const std::string& prefix) {
    std::string out;
    const std::string head = "const ValueMapEntry " + prefix;
    size_t pos = 0;
    while ((pos = table.find(head, pos)) != std::string::npos) {
        const size_t end = table.find("};", pos);
        out += table.substr(pos, end - pos);
        pos = end;
    }
    return out;
}

std::string valueMapEntry(const std::string& key, const std::string& value) {
    return "{\"" + key + "\", \"" + value + "\"}";
}

// Body of `AppsFlyerRpc::JsonValue AppsFlyerEncode(const <structName>& Value)`.
std::string encoderBody(const std::string& encoding, const std::string& structName) {
    const std::string head = "AppsFlyerEncode(const " + structName + "& Value)\n{";
    const size_t pos = encoding.find(head);
    if (pos == std::string::npos) {
        return {};
    }
    const size_t end = encoding.find("\n}\n", pos);
    return encoding.substr(pos, end - pos);
}

// Text of `struct APPSFLYERSDK_API <name>` up to its closing `};`.
std::string structBody(const std::string& header, const std::string& name) {
    const size_t pos = header.find("struct APPSFLYERSDK_API " + name + "\n");
    if (pos == std::string::npos) {
        return {};
    }
    return header.substr(pos, header.find("\n};", pos) - pos);
}

std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        out.push_back(line);
    }
    return out;
}

bool startsWith(const std::string& value, const std::string& prefix) {
    return value.compare(0, prefix.size(), prefix) == 0;
}

// Temp repo with the three input files.
fs::path makeRepo(const std::string& label, const Json& schema, const std::string& pinnedVersion,
                  const Json& pluginVersion) {
    const fs::path repo = newTempDir(label);
    writeFile(repo / "schema/appsflyer-plugins-rpc-schema.json", schema.dump(2) + "\n");
    writeFile(repo / "schema/rpc-schema.version", pinnedVersion + "\n");
    writeFile(repo / "version/plugin-version.json", pluginVersion.dump(2) + "\n");
    return repo;
}

int compile(const fs::path& repo, const fs::path& output, std::string& out, std::string& err,
            const std::map<std::string, std::string>& renames = {}, bool check = false) {
    CompilerOptions options;
    options.repoRoot = repo.string();
    options.outputRoot = output.string();
    options.renames = renames;
    options.check = check;
    std::ostringstream o;
    std::ostringstream e;
    const int code = runCompiler(options, o, e);
    out = o.str();
    err = e.str();
    return code;
}

// A minimal method with Android and iOS RPC entries.
Json syntheticMethod(const std::string& name) {
    Json m = Json::object();
    m["name"] = name;
    m["publicApi"] = Json::object();
    m["rpc"] = {{"android", {{"method", name}}}, {"ios", {{"method", name}}}};
    return m;
}

Json syntheticSchema(const std::string& version, const Json& methods) {
    return Json{{"schemaVersion", version}, {"methods", methods}};
}

Json pluginVersionJson(const std::string& version) {
    return Json{{"plugin", "unreal"}, {"pluginVersion", version}};
}

// ----- tests -------------------------------------------------------------------

void testGen02VisibilityRealSchema() {
    SchemaModel model;
    REQUIRE(buildRealModel(model));
    std::string pin = readFile(gRepoRoot / "schema/rpc-schema.version");
    pin.erase(pin.find_last_not_of(" \t\r\n") + 1);
    CHECK_EQ(model.schemaVersion, pin);
    CHECK_EQ(model.publicMethods().size(), size_t(80));

    std::set<std::string> internal;
    for (const auto& m : model.methods) {
        if (m.visibility == Visibility::Internal) {
            internal.insert(m.name);
        }
    }
    const std::set<std::string> expectedInternal = {"continueUserActivity", "handleLaunchOptions", "handleOpenUrl",
                                                    "handleOpenURL", "setPluginInfo"};
    CHECK(internal == expectedInternal);
    CHECK(model.hiddenMethods == std::vector<std::string>{"onPause"});
    CHECK_EQ(model.methods.size() + model.hiddenMethods.size(), realSchema().at("methods").size());

    // The emitted public API has exactly the public methods.
    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    const std::string api = fileNamed(files, "AppsFlyerApi.h");
    size_t declared = 0;
    for (const auto& line : lines(api)) {
        declared += startsWith(line, "\tstatic ") ? 1 : 0;
    }
    CHECK_EQ(declared, size_t(80));
    for (const auto& name : expectedInternal) {
        CHECK_NOT_CONTAINS(api, " " + pascalCase(name) + "(");
    }
    CHECK_NOT_CONTAINS(api, " OnPause(");
}

void testGen03VisibilityRules() {
    // Direct rule checks.
    const Json unrealPublic = Json::parse(R"({"plugins": {"unreal": "public", "default": "internal"}})");
    const Json unrealInternal = Json::parse(R"({"plugins": {"unreal": "internal"}})");
    const Json unrealNone = Json::parse(R"({"plugins": {"unreal": "none", "default": "public"}})");
    const Json defaultInternal = Json::parse(R"({"plugins": {"default": "internal", "cocos2dx": "public"}})");
    const Json defaultNone = Json::parse(R"({"plugins": {"default": "none"}})");
    const Json noPlugins = Json::parse(R"({"name": "x"})");
    const Json otherPluginOnly = Json::parse(R"({"plugins": {"cocos2dx": "none"}})");
    CHECK(visibilityFor(unrealPublic, "unreal") == Visibility::Public);
    CHECK(visibilityFor(unrealInternal, "unreal") == Visibility::Internal);
    CHECK(visibilityFor(unrealNone, "unreal") == Visibility::Hidden);
    CHECK(visibilityFor(defaultInternal, "unreal") == Visibility::Internal);
    CHECK(visibilityFor(defaultInternal, "cocos2dx") == Visibility::Public);
    CHECK(visibilityFor(defaultNone, "unreal") == Visibility::Hidden);
    CHECK(visibilityFor(noPlugins, "unreal") == Visibility::Public);
    CHECK(visibilityFor(otherPluginOnly, "unreal") == Visibility::Public);

    // End to end through the compiler on a synthetic schema.
    Json methods = Json::array();
    auto add = [&](const std::string& name, const Json& plugins) {
        Json m = syntheticMethod(name);
        if (!plugins.is_null()) {
            m["plugins"] = plugins;
        }
        m["publicApi"]["parameters"] =
            Json::parse(R"({"type": "object", "properties": {"value": {"type": "string"}}, "required": ["value"]})");
        methods.push_back(m);
    };
    add("unrealPublic", unrealPublic.at("plugins"));
    add("unrealInternal", unrealInternal.at("plugins"));
    add("unrealNone", unrealNone.at("plugins"));
    add("defaultInternal", defaultInternal.at("plugins"));
    add("noPlugins", Json());
    const Json schema = syntheticSchema("9.0.0", methods);

    SchemaModel model;
    std::string error;
    REQUIRE(buildModel(schema, "unreal", model, error));
    CHECK(model.hiddenMethods == std::vector<std::string>{"unrealNone"});
    std::vector<std::string> publicNames;
    for (const MethodModel* m : model.publicMethods()) {
        publicNames.push_back(m->name);
    }
    CHECK((publicNames == std::vector<std::string>{"unrealPublic", "noPlugins"}));

    const fs::path repo = makeRepo("gen03", schema, "9.0.0", pluginVersionJson("1.2.3"));
    const fs::path output = newTempDir("gen03-out");
    std::string out;
    std::string err;
    CHECK_EQ(compile(repo, output, out, err), int(kExitOk));
    const std::string api = readFile(output / kUnrealPublicGeneratedDir / "AppsFlyerApi.h");
    const std::string library = readFile(output / kUnrealPublicGeneratedDir / "AppsFlyerSDKLibrary.h");
    const std::string types = readFile(output / kUnrealPublicGeneratedDir / "AppsFlyerSchemaTypes.h");
    const std::string table = readFile(output / kUnrealPrivateGeneratedDir / "AppsFlyerRpcMethods.cpp");

    for (const std::string name : {"UnrealPublic", "NoPlugins"}) {
        CHECK_CONTAINS(api, " " + name + "(");
        CHECK_CONTAINS(library, " " + name + "(");
    }
    for (const std::string name : {"UnrealInternal", "DefaultInternal", "UnrealNone"}) {
        CHECK_NOT_CONTAINS(api, name);
        CHECK_NOT_CONTAINS(library, name);
        CHECK_NOT_CONTAINS(types, name);
    }
    CHECK_CONTAINS(table, "{\"unrealPublic\", true,");
    CHECK_CONTAINS(table, "{\"noPlugins\", true,");
    CHECK_CONTAINS(table, "{\"unrealInternal\", false,");
    CHECK_CONTAINS(table, "{\"defaultInternal\", false,");
    CHECK_NOT_CONTAINS(table, "unrealNone");
}

void testGen04Enums() {
    const Json schema = realSchema();
    SchemaModel model;
    REQUIRE(buildRealModel(model));
    const EnumModel* mediation = model.findEnum("mediationNetwork");
    const EnumModel* logLevel = model.findEnum("logLevel");
    REQUIRE(mediation != nullptr);
    REQUIRE(logLevel != nullptr);
    CHECK_EQ(mediation->values.size(), size_t(16));
    CHECK_EQ(logLevel->values.size(), size_t(6));
    CHECK_EQ(unrealEnumName("mediationNetwork"), std::string("EAppsFlyerMediationNetwork"));
    CHECK_EQ(unrealEnumName("logLevel"), std::string("EAppsFlyerLogLevel"));

    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    const std::string types = fileNamed(files, "AppsFlyerSchemaTypes.h");
    const std::string encoding = fileNamed(files, "AppsFlyerSchemaEncoding.cpp");
    const std::string table = fileNamed(files, "AppsFlyerRpcMethods.cpp");

    struct Case {
        const EnumModel* e;
        int count;
    };
    for (const Case& c : {Case{mediation, 16}, Case{logLevel, 6}}) {
        const std::string name = unrealEnumName(c.e->name);
        const size_t start = types.find("enum class " + name + " : uint8\n{\n");
        REQUIRE(start != std::string::npos);
        const std::string body = types.substr(start, types.find("};", start) - start);
        int emitted = 0;
        for (const auto& line : lines(body)) {
            emitted += line.find(" UMETA(DisplayName = ") != std::string::npos ? 1 : 0;
        }
        CHECK_EQ(emitted, c.count);
        for (const auto& key : c.e->values) {
            // Enumerator carries the schema key; the encoder maps it back to the schema key.
            CHECK_CONTAINS(body, "\t" + pascalCase(key) + " UMETA(DisplayName = \"" + key + "\"),");
            CHECK_CONTAINS(encoding, "\tcase " + name + "::" + pascalCase(key) + ":\n\t\treturn \"" + key + "\";");
        }
    }

    // Every schema key maps to its wire value in the method table.
    const std::string androidMaps = valueMapBlocks(table, "kAf_logAdRevenue_android_vm");
    const std::string iosMaps = valueMapBlocks(table, "kAf_logAdRevenue_ios_vm");
    const ValueMap androidSchema = schemaValueMap(schema, "logAdRevenue", "android", "/mediationNetwork");
    const ValueMap iosSchema = schemaValueMap(schema, "logAdRevenue", "ios", "/mediationNetwork");
    CHECK_EQ(androidSchema.size(), size_t(16));
    CHECK_EQ(iosSchema.size(), size_t(16));
    for (const auto& key : mediation->values) {
        CHECK_CONTAINS(androidMaps, valueMapEntry(key, lookup(androidSchema, key)));
        CHECK_CONTAINS(iosMaps, valueMapEntry(key, lookup(iosSchema, key)));
    }
    const std::string logMaps = valueMapBlocks(table, "kAf_setLogLevel_android_vm");
    for (const auto& key : logLevel->values) {
        std::string upper = key;
        std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char ch) { return char(std::toupper(ch)); });
        CHECK_CONTAINS(logMaps, valueMapEntry(key, upper));
    }
}

void testGen05Transforms() {
    const Json schema = realSchema();
    SchemaModel model;
    REQUIRE(buildRealModel(model));

    const MethodModel* setLogLevel = findMethod(model, "setLogLevel");
    const MethodModel* logAdRevenue = findMethod(model, "logAdRevenue");
    const MethodModel* purchase = findMethod(model, "validateAndLogInAppPurchase");
    REQUIRE(setLogLevel && logAdRevenue && purchase);

    const MappingModel* androidLog = findMapping(setLogLevel->android, "/logLevel");
    const MappingModel* androidMediation = findMapping(logAdRevenue->android, "/mediationNetwork");
    const MappingModel* iosMediation = findMapping(logAdRevenue->ios, "/mediationNetwork");
    const MappingModel* androidPurchase = findMapping(purchase->android, "/purchaseType");
    const MappingModel* iosPurchase = findMapping(purchase->ios, "/transaction/purchaseType");
    REQUIRE(androidLog && androidMediation && iosMediation && androidPurchase && iosPurchase);

    CHECK_EQ(androidLog->transform, std::string("androidLogLevel"));
    CHECK_EQ(androidMediation->transform, std::string("androidMediationNetwork"));
    CHECK_EQ(iosMediation->transform, std::string("iosMediationNetwork"));
    CHECK_EQ(androidPurchase->transform, std::string("androidPurchaseType"));
    CHECK_EQ(iosPurchase->transform, std::string("iosPurchaseType"));

    // androidLogLevel: upper case.
    const ValueMap expectedLog = {{"none", "NONE"},   {"error", "ERROR"}, {"warning", "WARNING"},
                                  {"info", "INFO"},   {"debug", "DEBUG"}, {"verbose", "VERBOSE"}};
    CHECK(androidLog->valueMap == expectedLog);

    // androidPurchaseType: camelCase -> snake_case. iosPurchaseType: identity.
    CHECK((androidPurchase->valueMap == ValueMap{{"oneTimePurchase", "one_time_purchase"}, {"subscription", "subscription"}}));
    CHECK((iosPurchase->valueMap == ValueMap{{"oneTimePurchase", "oneTimePurchase"}, {"subscription", "subscription"}}));
    CHECK_EQ(androidPurchase->from, std::string("purchase"));
    CHECK_EQ(androidPurchase->path, std::string("/purchaseType"));

    // Mediation transforms come from the schema's valueMaps.
    CHECK(androidMediation->valueMap == schemaValueMap(schema, "logAdRevenue", "android", "/mediationNetwork"));
    CHECK(iosMediation->valueMap == schemaValueMap(schema, "logAdRevenue", "ios", "/mediationNetwork"));
    CHECK_EQ(lookup(androidMediation->valueMap, "customMediation"), std::string("custom_mediation"));
    CHECK_EQ(lookup(iosMediation->valueMap, "customMediation"), std::string("custom"));
    CHECK_EQ(lookup(androidMediation->valueMap, "directMonetizationNetwork"),
             std::string("direct_monetization_network"));
    CHECK_EQ(lookup(iosMediation->valueMap, "directMonetizationNetwork"), std::string("directmonetization"));
    CHECK_EQ(lookup(androidMediation->valueMap, "applovinMax"), std::string("applovin_max"));

    // Built-in transforms directly.
    ValueMap map;
    CHECK(applyBuiltInTransform("androidPurchaseType", {"oneTimePurchase", "subscription", "aBC"}, map));
    CHECK((map == ValueMap{{"oneTimePurchase", "one_time_purchase"}, {"subscription", "subscription"}, {"aBC", "a_b_c"}}));
    CHECK(applyBuiltInTransform("androidLogLevel", {"warning"}, map));
    CHECK((map == ValueMap{{"warning", "WARNING"}}));
    CHECK(applyBuiltInTransform("iosPurchaseType", {"oneTimePurchase"}, map));
    CHECK((map == ValueMap{{"oneTimePurchase", "oneTimePurchase"}}));
    CHECK(!applyBuiltInTransform("noSuchTransform", {"a"}, map));
    CHECK(map.empty());

    // The emitted method table carries the mapped values.
    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    const std::string table = fileNamed(files, "AppsFlyerRpcMethods.cpp");
    const std::string logMaps = valueMapBlocks(table, "kAf_setLogLevel_android_vm");
    for (const auto& kv : expectedLog) {
        CHECK_CONTAINS(logMaps, valueMapEntry(kv.first, kv.second));
    }
    const std::string androidPurchaseMaps = valueMapBlocks(table, "kAf_validateAndLogInAppPurchase_android_vm");
    const std::string iosPurchaseMaps = valueMapBlocks(table, "kAf_validateAndLogInAppPurchase_ios_vm");
    CHECK_CONTAINS(androidPurchaseMaps, valueMapEntry("oneTimePurchase", "one_time_purchase"));
    CHECK_CONTAINS(androidPurchaseMaps, valueMapEntry("subscription", "subscription"));
    CHECK_CONTAINS(iosPurchaseMaps, valueMapEntry("oneTimePurchase", "oneTimePurchase"));
    CHECK_CONTAINS(iosPurchaseMaps, valueMapEntry("subscription", "subscription"));
    CHECK_CONTAINS(valueMapBlocks(table, "kAf_logAdRevenue_android_vm"), valueMapEntry("customMediation", "custom_mediation"));
    CHECK_CONTAINS(valueMapBlocks(table, "kAf_logAdRevenue_ios_vm"), valueMapEntry("customMediation", "custom"));
    // Mapping rows point at the value maps.
    CHECK_CONTAINS(table, "{\"/purchaseType\", \"purchase\", \"/purchaseType\", kAf_validateAndLogInAppPurchase_android_vm");
    CHECK_CONTAINS(table, "{\"/transaction/purchaseType\", \"purchase\", \"/purchaseType\", "
                          "kAf_validateAndLogInAppPurchase_ios_vm");
    CHECK_CONTAINS(table, "{\"/logLevel\", \"logLevel\", nullptr, kAf_setLogLevel_android_vm0, 6}");
}

void testGen06Determinism() {
    SchemaModel first;
    SchemaModel second;
    REQUIRE(buildRealModel(first));
    REQUIRE(buildRealModel(second));
    std::vector<EmittedFile> a;
    std::vector<EmittedFile> b;
    REQUIRE(emitFiles(first, defaultOptions(), a));
    REQUIRE(emitFiles(second, defaultOptions(), b));
    REQUIRE(a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) {
        CHECK_EQ(a[i].path, b[i].path);
        CHECK(a[i].content == b[i].content);
    }

    // Full compiler runs on the real inputs into two temp output roots.
    const fs::path outA = newTempDir("gen06-a");
    const fs::path outB = newTempDir("gen06-b");
    std::string out;
    std::string err;
    CHECK_EQ(compile(gRepoRoot, outA, out, err), int(kExitOk));
    CHECK_EQ(compile(gRepoRoot, outB, out, err), int(kExitOk));
    size_t compared = 0;
    for (const auto& file : a) {
        const std::string inA = readFile(outA / file.path);
        const std::string inB = readFile(outB / file.path);
        CHECK(!inA.empty());
        CHECK(inA == inB);
        CHECK(inA == file.content);
        ++compared;
    }
    CHECK_EQ(compared, size_t(9));

    // A rerun into the same root writes nothing and --check reports up to date.
    CHECK_EQ(compile(gRepoRoot, outA, out, err), int(kExitOk));
    CHECK_NOT_CONTAINS(out, "Wrote ");
    CHECK_EQ(compile(gRepoRoot, outA, out, err, {}, true), int(kExitOk));
}

void testGen07VersionPin() {
    const std::string pinned = readFile(gRepoRoot / "schema/rpc-schema.version");
    std::string trimmed = pinned;
    trimmed.erase(trimmed.find_last_not_of(" \t\r\n") + 1);
    CHECK_EQ(trimmed, realSchema().value("schemaVersion", std::string()));

    Json methods = Json::array({syntheticMethod("ping")});
    const Json schema = syntheticSchema("2.0.0", methods);
    std::string out;
    std::string err;

    const fs::path good = makeRepo("gen07-good", schema, "2.0.0", pluginVersionJson("1.0.0"));
    CHECK_EQ(compile(good, newTempDir("gen07-good-out"), out, err), int(kExitOk));

    const fs::path bad = makeRepo("gen07-bad", schema, "2.0.1", pluginVersionJson("1.0.0"));
    const fs::path badOut = newTempDir("gen07-bad-out");
    const int code = compile(bad, badOut, out, err);
    CHECK(code != 0);
    CHECK_EQ(code, int(kExitVersionMismatch));
    CHECK_CONTAINS(err, "2.0.1");
    CHECK(!fs::exists(badOut / kUnrealPublicGeneratedDir));

    const fs::path missing = makeRepo("gen07-missing", schema, "2.0.0", pluginVersionJson("1.0.0"));
    fs::remove(missing / "schema/rpc-schema.version");
    CHECK_EQ(compile(missing, newTempDir("gen07-missing-out"), out, err), int(kExitInputError));
}

void testGen08PluginMetadata() {
    Json methods = Json::array({syntheticMethod("ping")});
    const Json schema = syntheticSchema("3.1.4", methods);
    std::string out;
    std::string err;

    const fs::path repo = makeRepo("gen08", schema, "3.1.4", pluginVersionJson("8.9.10-test"));
    const fs::path output = newTempDir("gen08-out");
    CHECK_EQ(compile(repo, output, out, err), int(kExitOk));
    const std::string metadata = readFile(output / kUnrealPublicGeneratedDir / "AppsFlyerPluginMetadata.h");
    CHECK_CONTAINS(metadata, "AppsFlyerPluginId[] = \"unreal\";");
    CHECK_CONTAINS(metadata, "AppsFlyerPluginVersion[] = \"8.9.10-test\";");
    CHECK_CONTAINS(metadata, "AppsFlyerRpcSchemaVersion[] = \"3.1.4\";");

    // The real inputs.
    const Json realVersion = Json::parse(readFile(gRepoRoot / "version/plugin-version.json"));
    const fs::path realOut = newTempDir("gen08-real-out");
    CHECK_EQ(compile(gRepoRoot, realOut, out, err), int(kExitOk));
    const std::string realMetadata = readFile(realOut / kUnrealPublicGeneratedDir / "AppsFlyerPluginMetadata.h");
    CHECK_CONTAINS(realMetadata, "AppsFlyerPluginId[] = \"unreal\";");
    CHECK_CONTAINS(realMetadata,
                   "AppsFlyerPluginVersion[] = \"" + realVersion.value("pluginVersion", std::string("?")) + "\";");

    // Missing or empty pluginVersion fails.
    const fs::path noVersion = makeRepo("gen08-missing", schema, "3.1.4", Json{{"plugin", "unreal"}});
    const fs::path noVersionOut = newTempDir("gen08-missing-out");
    const int code = compile(noVersion, noVersionOut, out, err);
    CHECK(code != 0);
    CHECK_EQ(code, int(kExitInputError));
    CHECK_CONTAINS(err, "pluginVersion");
    CHECK(!fs::exists(noVersionOut / kUnrealPublicGeneratedDir));

    const fs::path emptyVersion = makeRepo("gen08-empty", schema, "3.1.4", pluginVersionJson(""));
    CHECK_EQ(compile(emptyVersion, newTempDir("gen08-empty-out"), out, err), int(kExitInputError));
}

void testGen09UhtLint() {
    SchemaModel model;
    REQUIRE(buildRealModel(model));
    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    REQUIRE(!files.empty());

    const std::string publicDir = std::string(kUnrealPublicGeneratedDir) + "/";
    int reflectedHeaders = 0;
    int enums = 0;
    int structs = 0;
    int classes = 0;
    for (const auto& file : files) {
        const std::string name = fs::path(file.path).filename().string();
        const std::string ext = fs::path(file.path).extension().string();
        if (name.size() >= 12 && name.compare(name.size() - 12, 12, ".generated.h") == 0) {
            reportFailure(__FILE__, __LINE__, "emitted file named *.generated.h: " + file.path);
        }
        const bool isPublic = startsWith(file.path, publicDir);
        if (isPublic && file.content.find("namespace") != std::string::npos) {
            reportFailure(__FILE__, __LINE__, "namespace in " + file.path);
        }
        const bool reflected = file.content.find("UENUM(") != std::string::npos ||
                               file.content.find("USTRUCT(") != std::string::npos ||
                               file.content.find("UCLASS(") != std::string::npos;
        if (!reflected) {
            continue;
        }
        ++reflectedHeaders;
        CHECK_EQ(ext, std::string(".h"));
        CHECK(isPublic);
        if (file.content.find("std::") != std::string::npos) {
            reportFailure(__FILE__, __LINE__, "std:: in reflected header " + file.path);
        }
        // The header includes its own .generated.h as its last include.
        const std::string stem = fs::path(file.path).stem().string();
        const std::string ownInclude = "#include \"" + stem + ".generated.h\"";
        const size_t own = file.content.find(ownInclude);
        CHECK(own != std::string::npos);
        CHECK(file.content.rfind("#include ") == own);

        const auto text = lines(file.content);
        for (size_t i = 0; i < text.size(); ++i) {
            const std::string& line = text[i];
            const std::string next = i + 1 < text.size() ? text[i + 1] : std::string();
            if (startsWith(line, "UENUM(")) {
                ++enums;
                const bool ok = startsWith(next, "enum class E") && next.size() > 12 &&
                                std::isupper(static_cast<unsigned char>(next[12])) &&
                                next.find(" : uint8") != std::string::npos;
                if (!ok) {
                    reportFailure(__FILE__, __LINE__, "bad UENUM declaration: " + next);
                }
            } else if (startsWith(line, "USTRUCT(")) {
                ++structs;
                if (!startsWith(next, "struct APPSFLYERSDK_API F")) {
                    reportFailure(__FILE__, __LINE__, "bad USTRUCT declaration: " + next);
                }
            } else if (startsWith(line, "UCLASS(")) {
                ++classes;
                if (!startsWith(next, "class APPSFLYERSDK_API U")) {
                    reportFailure(__FILE__, __LINE__, "bad UCLASS declaration: " + next);
                }
            }
        }
    }
    CHECK_EQ(reflectedHeaders, 2);
    CHECK_EQ(enums, int(model.enums.size()));
    CHECK(structs > 0);
    CHECK_EQ(classes, 1);

    // Only the engine-neutral method table may use namespaces; it is private.
    const std::string table = fileNamed(files, "AppsFlyerRpcMethods.cpp");
    CHECK_CONTAINS(table, "namespace AppsFlyerRpc");
}

// Synthetic schema covering presence flags and defaults.
Json presenceSchema() {
    Json m = syntheticMethod("configure");
    m["publicApi"]["parameters"] = Json::parse(R"({
      "type": "object",
      "properties": {
        "reqStr": {"type": "string"},
        "optStr": {"type": "string"},
        "nullStr": {"type": ["string", "null"]},
        "reqNull": {"type": ["string", "null"]},
        "optInt": {"type": "integer"},
        "nullBool": {"type": ["boolean", "null"]},
        "defBool": {"type": "boolean", "default": true},
        "defFalse": {"type": "boolean", "default": false},
        "defStr": {"type": "string", "default": "abc"},
        "defEmpty": {"type": "string", "default": ""},
        "defInt": {"type": "integer", "default": 5},
        "defNum": {"type": "number", "default": 1.5},
        "defEnum": {"type": "string", "enum": ["alpha", "beta"], "default": "beta"}
      },
      "required": ["reqStr", "reqNull"]
    })");
    return syntheticSchema("1.0.0", Json::array({m}));
}

void testGen10PresenceFlags() {
    SchemaModel model;
    std::string error;
    REQUIRE(buildModel(presenceSchema(), "unreal", model, error));
    const StructModel* params = findStruct(model, "configure", "");
    REQUIRE(params != nullptr);
    for (const std::string name : {"optStr", "nullStr", "reqNull", "optInt", "nullBool"}) {
        const FieldModel* f = findField(*params, name);
        REQUIRE(f != nullptr);
        if (!f->needsPresenceFlag()) {
            reportFailure(__FILE__, __LINE__, name + " should need a presence flag");
        }
    }
    CHECK(!findField(*params, "reqStr")->needsPresenceFlag());

    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    const std::string structText = structBody(fileNamed(files, "AppsFlyerSchemaTypes.h"), "FAppsFlyerConfigureParams");
    const std::string encoder = encoderBody(fileNamed(files, "AppsFlyerSchemaEncoding.cpp"), "FAppsFlyerConfigureParams");
    REQUIRE(!structText.empty());
    REQUIRE(!encoder.empty());

    // Value member plus a bHas flag defaulting to false, and a fluent setter.
    CHECK_CONTAINS(structText, "\tFString OptStr;\n");
    CHECK_CONTAINS(structText, "\tbool bHasOptStr = false;\n");
    CHECK_CONTAINS(structText, "\tFString NullStr;\n");
    CHECK_CONTAINS(structText, "\tbool bHasNullStr = false;\n");
    CHECK_CONTAINS(structText, "\tbool bHasReqNull = false;\n");
    CHECK_CONTAINS(structText, "\tint64 OptInt = 0;\n");
    CHECK_CONTAINS(structText, "\tbool bHasOptInt = false;\n");
    CHECK_CONTAINS(structText, "\tbool bNullBool = false;\n");
    CHECK_CONTAINS(structText, "\tbool bHasNullBool = false;\n");
    CHECK_CONTAINS(structText, "EditCondition = \"bHasOptStr\"");
    CHECK_CONTAINS(structText, "FAppsFlyerConfigureParams& SetOptStr(const FString& InValue)");
    CHECK_NOT_CONTAINS(structText, "bHasReqStr");

    // Optional fields are left out when the flag is false.
    for (const std::string name : {"optStr", "nullStr", "optInt", "nullBool"}) {
        const std::string flag = "bHas" + pascalCase(name);
        const std::string block = "\tif (Value." + flag + ")\n\t{\n\t\tOut.set(\"" + name + "\", ";
        const size_t pos = encoder.find(block);
        if (pos == std::string::npos) {
            reportFailure(__FILE__, __LINE__, "no guarded encode for " + name);
            continue;
        }
        const size_t close = encoder.find("\t}\n", pos);
        if (startsWith(encoder.substr(close + 3), "\telse")) {
            reportFailure(__FILE__, __LINE__, name + " is sent when its flag is false");
        }
        // No unguarded set of the same key.
        if (encoder.find("\n\tOut.set(\"" + name + "\"") != std::string::npos) {
            reportFailure(__FILE__, __LINE__, name + " has an unguarded encode");
        }
    }
    // A required nullable field keeps its key: null when the flag is false.
    CHECK_CONTAINS(encoder, "\tif (Value.bHasReqNull)\n\t{\n\t\tOut.set(\"reqNull\", ");
    CHECK_CONTAINS(encoder, "\telse\n\t{\n\t\tOut.set(\"reqNull\", AppsFlyerRpc::JsonValue::null());\n\t}\n");
    CHECK_CONTAINS(encoder, "\tOut.set(\"reqStr\", AppsFlyerRpcUnreal::ToJson(Value.ReqStr));\n");

    // Real schema: setConsentData's nullable booleans and init's optional appId.
    SchemaModel real;
    REQUIRE(buildRealModel(real));
    std::vector<EmittedFile> realFiles;
    REQUIRE(emitFiles(real, defaultOptions(), realFiles));
    const std::string consent =
        encoderBody(fileNamed(realFiles, "AppsFlyerSchemaEncoding.cpp"), "FAppsFlyerSetConsentDataParams");
    CHECK_CONTAINS(consent, "\tif (Value.bHasHasConsentForDataUsage)\n\t{\n\t\tOut.set(\"hasConsentForDataUsage\"");
    CHECK_NOT_CONTAINS(consent, "else");
    const std::string init = encoderBody(fileNamed(realFiles, "AppsFlyerSchemaEncoding.cpp"), "FAppsFlyerInitParams");
    CHECK_CONTAINS(init, "\tif (Value.bHasAppId)\n\t{\n\t\tOut.set(\"appId\"");
}

void testGen12Defaults() {
    SchemaModel model;
    std::string error;
    REQUIRE(buildModel(presenceSchema(), "unreal", model, error));
    const StructModel* params = findStruct(model, "configure", "");
    REQUIRE(params != nullptr);
    for (const std::string name : {"defBool", "defFalse", "defStr", "defEmpty", "defInt", "defNum", "defEnum"}) {
        const FieldModel* f = findField(*params, name);
        REQUIRE(f != nullptr);
        CHECK(f->hasDefault);
        if (f->needsPresenceFlag()) {
            reportFailure(__FILE__, __LINE__, name + " has a default but needs a presence flag");
        }
    }

    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    const std::string structText = structBody(fileNamed(files, "AppsFlyerSchemaTypes.h"), "FAppsFlyerConfigureParams");
    const std::string encoder = encoderBody(fileNamed(files, "AppsFlyerSchemaEncoding.cpp"), "FAppsFlyerConfigureParams");
    REQUIRE(!structText.empty());
    REQUIRE(!encoder.empty());

    // Members start at the schema default; no bHas flag.
    CHECK_CONTAINS(structText, "\tbool bDefBool = true;\n");
    CHECK_CONTAINS(structText, "\tbool bDefFalse = false;\n");
    CHECK_CONTAINS(structText, "\tFString DefStr = TEXT(\"abc\");\n");
    CHECK_CONTAINS(structText, "\tFString DefEmpty;\n");
    CHECK_CONTAINS(structText, "\tint64 DefInt = 5;\n");
    CHECK_CONTAINS(structText, "\tdouble DefNum = 1.5;\n");
    CHECK_CONTAINS(structText, "\tEAppsFlyerDefEnum DefEnum = EAppsFlyerDefEnum::Beta;\n");
    for (const std::string name : {"DefBool", "DefFalse", "DefStr", "DefEmpty", "DefInt", "DefNum", "DefEnum"}) {
        CHECK_NOT_CONTAINS(structText, "bHas" + name);
    }

    // Always encoded, so the default goes out when the caller leaves the member unchanged.
    CHECK_CONTAINS(encoder, "\tOut.set(\"defBool\", AppsFlyerRpc::JsonValue::fromBool(Value.bDefBool));\n");
    CHECK_CONTAINS(encoder, "\tOut.set(\"defStr\", AppsFlyerRpcUnreal::ToJson(Value.DefStr));\n");
    CHECK_CONTAINS(encoder, "\tOut.set(\"defEmpty\", AppsFlyerRpcUnreal::ToJson(Value.DefEmpty));\n");
    CHECK_CONTAINS(encoder, "\tOut.set(\"defInt\", AppsFlyerRpc::JsonValue::fromInt(Value.DefInt));\n");
    CHECK_CONTAINS(encoder, "\tOut.set(\"defNum\", AppsFlyerRpc::JsonValue::fromDouble(Value.DefNum));\n");
    CHECK_CONTAINS(encoder,
                   "\tOut.set(\"defEnum\", AppsFlyerRpc::JsonValue::fromString(AppsFlyerSchemaKey(Value.DefEnum)));\n");

    // Real schema: generateInviteLink.awaitResponse defaults to true, logEvent.awaitResponse to false.
    SchemaModel real;
    REQUIRE(buildRealModel(real));
    std::vector<EmittedFile> realFiles;
    REQUIRE(emitFiles(real, defaultOptions(), realFiles));
    const std::string types = fileNamed(realFiles, "AppsFlyerSchemaTypes.h");
    const std::string invite = structBody(types, "FAppsFlyerGenerateInviteLinkParams");
    CHECK_CONTAINS(invite, "\tbool bAwaitResponse = true;\n");
    CHECK_NOT_CONTAINS(invite, "bHasAwaitResponse");
    CHECK_CONTAINS(structBody(types, "FAppsFlyerLogEventParams"), "\tbool bAwaitResponse = false;\n");
    CHECK_CONTAINS(encoderBody(fileNamed(realFiles, "AppsFlyerSchemaEncoding.cpp"), "FAppsFlyerGenerateInviteLinkParams"),
                   "\tOut.set(\"awaitResponse\", AppsFlyerRpc::JsonValue::fromBool(Value.bAwaitResponse));\n");
}

void testGen11Renames() {
    SchemaModel model;
    REQUIRE(buildRealModel(model));
    const MethodModel* uid = findMethod(model, "getAppsFlyerUID");
    REQUIRE(uid != nullptr);

    UnrealEmitOptions plain = defaultOptions();
    CHECK(plain.renames.empty());
    CHECK_EQ(unrealApiName(*uid, plain), std::string("GetAppsFlyerUID"));
    std::vector<EmittedFile> plainFiles;
    REQUIRE(emitFiles(model, plain, plainFiles));
    CHECK_CONTAINS(fileNamed(plainFiles, "AppsFlyerApi.h"), " GetAppsFlyerUID(");
    CHECK_CONTAINS(fileNamed(plainFiles, "AppsFlyerSDKLibrary.h"), " GetAppsFlyerUID(");
    CHECK_NOT_CONTAINS(fileNamed(plainFiles, "AppsFlyerApi.h"), "FetchAppsFlyerUID");

    UnrealEmitOptions renamed = defaultOptions();
    renamed.renames = {{"getAppsFlyerUID", "fetchAppsFlyerUID"}};
    CHECK_EQ(unrealApiName(*uid, renamed), std::string("FetchAppsFlyerUID"));
    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, renamed, files));
    const std::string api = fileNamed(files, "AppsFlyerApi.h");
    const std::string apiSource = fileNamed(files, "AppsFlyerApi.cpp");
    const std::string library = fileNamed(files, "AppsFlyerSDKLibrary.h");
    const std::string librarySource = fileNamed(files, "AppsFlyerSDKLibrary.cpp");
    const std::string table = fileNamed(files, "AppsFlyerRpcMethods.cpp");
    CHECK_CONTAINS(api, " FetchAppsFlyerUID(");
    CHECK_NOT_CONTAINS(api, "GetAppsFlyerUID");
    CHECK_CONTAINS(library, " FetchAppsFlyerUID(");
    CHECK_NOT_CONTAINS(library, "GetAppsFlyerUID");
    CHECK_CONTAINS(librarySource, "UAppsFlyerSDKLibrary::FetchAppsFlyerUID(");
    CHECK_CONTAINS(apiSource, "FAppsFlyerApi::FetchAppsFlyerUID(");
    // The wire method stays the schema name.
    CHECK_CONTAINS(apiSource, "Execute<FAppsFlyerStringResult>(\"getAppsFlyerUID\", ");
    CHECK_CONTAINS(table, "{\"getAppsFlyerUID\", true,");
    CHECK_NOT_CONTAINS(table, "fetchAppsFlyerUID");
    CHECK(table == fileNamed(plainFiles, "AppsFlyerRpcMethods.cpp"));
    if (uid->android.available) {
        CHECK_CONTAINS(table, "{\"" + uid->android.wireMethod + "\", ");
    }
    // Other methods keep their names.
    CHECK_CONTAINS(api, " GetSdkVersion(");

    // Through the compiler.
    const fs::path output = newTempDir("gen11-out");
    std::string out;
    std::string err;
    CHECK_EQ(compile(gRepoRoot, output, out, err, renamed.renames), int(kExitOk));
    CHECK_CONTAINS(readFile(output / kUnrealPublicGeneratedDir / "AppsFlyerApi.h"), " FetchAppsFlyerUID(");
    CHECK_CONTAINS(readFile(output / kUnrealPrivateGeneratedDir / "AppsFlyerRpcMethods.cpp"),
                   "{\"getAppsFlyerUID\", true,");
}

void testGen13TypedResults() {
    SchemaModel model;
    REQUIRE(buildRealModel(model));
    const std::set<std::string> expectedString = {"generateInviteLink", "getAppsFlyerUID", "getAttributionId",
                                                  "getHostName",        "getHostPrefix",   "getOutOfStore",
                                                  "getSdkVersion"};
    const std::set<std::string> expectedBool = {"isPreInstalledApp", "isSessionReady", "isStopped"};
    std::set<std::string> stringResults;
    std::set<std::string> boolResults;
    for (const MethodModel* m : model.publicMethods()) {
        if (m->result == ResultKind::String || m->result == ResultKind::NullableString) {
            stringResults.insert(m->name);
        } else if (m->result == ResultKind::Boolean) {
            boolResults.insert(m->name);
        }
    }
    CHECK(stringResults == expectedString);
    CHECK(boolResults == expectedBool);

    std::vector<EmittedFile> files;
    REQUIRE(emitFiles(model, defaultOptions(), files));
    const std::string api = fileNamed(files, "AppsFlyerApi.h");
    const std::string library = fileNamed(files, "AppsFlyerSDKLibrary.h");
    int stringTasks = 0;
    int boolTasks = 0;
    int plainTasks = 0;
    for (const MethodModel* m : model.publicMethods()) {
        const std::string name = pascalCase(m->name);
        std::string task = "FAppsFlyerTask";
        std::string result = "FAppsFlyerResult";
        std::string delegate = "FAppsFlyerResultDelegate";
        if (expectedString.count(m->name)) {
            task = "FAppsFlyerStringTask";
            result = "FAppsFlyerStringResult";
            delegate = "FAppsFlyerStringResultDelegate";
            ++stringTasks;
        } else if (expectedBool.count(m->name)) {
            task = "FAppsFlyerBoolTask";
            result = "FAppsFlyerBoolResult";
            delegate = "FAppsFlyerBoolResultDelegate";
            ++boolTasks;
        } else {
            ++plainTasks;
        }
        const std::string decl = "\tstatic " + task + " " + name + "(";
        const size_t pos = api.find(decl);
        if (pos == std::string::npos) {
            reportFailure(__FILE__, __LINE__, "missing or mistyped API declaration: " + decl);
            continue;
        }
        const std::string line = api.substr(pos, api.find('\n', pos) - pos);
        CHECK_CONTAINS(line, "TFunction<void(const " + result + "&)> OnComplete = nullptr");
        const size_t libPos = library.find("\tstatic void " + name + "(");
        if (libPos == std::string::npos) {
            reportFailure(__FILE__, __LINE__, "missing Blueprint declaration for " + name);
            continue;
        }
        CHECK_CONTAINS(library.substr(libPos, library.find('\n', libPos) - libPos),
                       "const " + delegate + "& OnComplete");
    }
    CHECK_EQ(stringTasks, 7);
    CHECK_EQ(boolTasks, 3);
    CHECK_EQ(plainTasks, 70);

    // Count by declaration text too, so no stray typed task is emitted.
    int stringDecls = 0;
    int boolDecls = 0;
    int plainDecls = 0;
    for (const auto& line : lines(api)) {
        stringDecls += startsWith(line, "\tstatic FAppsFlyerStringTask ") ? 1 : 0;
        boolDecls += startsWith(line, "\tstatic FAppsFlyerBoolTask ") ? 1 : 0;
        plainDecls += startsWith(line, "\tstatic FAppsFlyerTask ") ? 1 : 0;
    }
    CHECK_EQ(stringDecls, 7);
    CHECK_EQ(boolDecls, 3);
    CHECK_EQ(plainDecls, 70);
}

struct TestCase {
    const char* id;
    const char* name;
    void (*fn)();
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: af-schema-compiler-tests <repo-root>\n";
        return 2;
    }
    gRepoRoot = fs::absolute(argv[1]);
    if (!fs::exists(gRepoRoot / "schema/appsflyer-plugins-rpc-schema.json")) {
        std::cerr << "no schema under " << gRepoRoot.string() << "\n";
        return 2;
    }
    std::random_device rd;
    gTempRoot = fs::temp_directory_path() / ("af-schema-compiler-tests-" + std::to_string(rd()));
    fs::create_directories(gTempRoot);

    const TestCase tests[] = {
        {"T-GEN-02", "visibility for unreal on the real schema", testGen02VisibilityRealSchema},
        {"T-GEN-03", "visibility rules on a synthetic schema", testGen03VisibilityRules},
        {"T-GEN-04", "enum emission", testGen04Enums},
        {"T-GEN-05", "transforms and value maps", testGen05Transforms},
        {"T-GEN-06", "determinism", testGen06Determinism},
        {"T-GEN-07", "schema version pin", testGen07VersionPin},
        {"T-GEN-08", "plugin metadata", testGen08PluginMetadata},
        {"T-GEN-09", "UHT naming lint", testGen09UhtLint},
        {"T-GEN-10", "optional and nullable fields", testGen10PresenceFlags},
        {"T-GEN-11", "rename table", testGen11Renames},
        {"T-GEN-12", "fields with schema defaults", testGen12Defaults},
        {"T-GEN-13", "typed results", testGen13TypedResults},
    };
    int failedTests = 0;
    for (const TestCase& t : tests) {
        gTestFailures = 0;
        std::cout << "[ RUN  ] " << t.id << " " << t.name << "\n" << std::flush;
        try {
            t.fn();
        } catch (const std::exception& e) {
            reportFailure(__FILE__, __LINE__, std::string("exception: ") + e.what());
        }
        std::cout << (gTestFailures == 0 ? "[ PASS ] " : "[ FAIL ] ") << t.id << "\n" << std::flush;
        failedTests += gTestFailures == 0 ? 0 : 1;
    }

    std::error_code ec;
    fs::remove_all(gTempRoot, ec);

    const int total = static_cast<int>(sizeof(tests) / sizeof(tests[0]));
    std::cout << "\n" << (total - failedTests) << "/" << total << " tests passed, " << gFailures
              << " failed checks\n";
    return gFailures == 0 ? 0 : 1;
}
