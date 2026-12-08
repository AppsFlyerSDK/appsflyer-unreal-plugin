// Unreal emitter: turns the schema model into the plugin's generated sources.

#pragma once

#include "model/schema_model.hpp"

#include <map>
#include <string>
#include <vector>

namespace afcodegen {

struct EmittedFile {
    std::string path;  // relative to the repository root
    std::string content;
};

struct UnrealEmitOptions {
    std::string pluginVersion;
    // Schema method name -> public API name (before PascalCase). Empty for Unreal: the
    // API keeps schema names. The wire method never changes.
    std::map<std::string, std::string> renames;
};

constexpr const char* kUnrealPublicGeneratedDir = "AppsFlyerSDK/Source/AppsFlyerSDK/Public/Generated";
constexpr const char* kUnrealPrivateGeneratedDir = "AppsFlyerSDK/Source/AppsFlyerSDK/Private/Generated";

// Files are returned in a fixed order with deterministic content.
bool emitUnreal(const SchemaModel& model, const UnrealEmitOptions& options, std::vector<EmittedFile>& files,
                std::string& error);

// Names used by the emitter, exposed for tests.
std::string unrealApiName(const MethodModel& method, const UnrealEmitOptions& options);
std::string unrealStructName(const StructModel& model);
std::string unrealEnumName(const std::string& schemaEnumName);

} // namespace afcodegen
