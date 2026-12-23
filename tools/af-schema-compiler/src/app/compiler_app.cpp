#include "app/compiler_app.hpp"

#include "emit_unreal/unreal_emitter.hpp"
#include "model/schema_model.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace afcodegen {

namespace {

bool readText(const fs::path& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    text = buffer.str();
    return true;
}

std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool readJson(const fs::path& path, Json& json, std::ostream& err) {
    std::string text;
    if (!readText(path, text)) {
        err << "Cannot read " << path.string() << "\n";
        return false;
    }
    json = Json::parse(text, nullptr, false);
    if (json.is_discarded()) {
        err << "Invalid JSON in " << path.string() << "\n";
        return false;
    }
    return true;
}

} // namespace

int runCompiler(const CompilerOptions& options, std::ostream& out, std::ostream& err) {
    const fs::path repo = fs::absolute(options.repoRoot.empty() ? "." : options.repoRoot);
    const fs::path outputRoot = options.outputRoot.empty() ? repo : fs::absolute(options.outputRoot);

    Json schema;
    if (!readJson(repo / "schema/appsflyer-plugins-rpc-schema.json", schema, err)) {
        return kExitInputError;
    }

    std::string pinned;
    if (!readText(repo / "schema/rpc-schema.version", pinned)) {
        err << "Cannot read schema/rpc-schema.version\n";
        return kExitInputError;
    }
    pinned = trim(pinned);
    const std::string schemaVersion = schema.value("schemaVersion", "");
    if (pinned != schemaVersion) {
        err << "schema/rpc-schema.version is \"" << pinned << "\" but the schema JSON has schemaVersion \""
            << schemaVersion << "\"\n";
        return kExitVersionMismatch;
    }

    Json pluginVersion;
    if (!readJson(repo / "version/plugin-version.json", pluginVersion, err)) {
        return kExitInputError;
    }
    const std::string pluginId = pluginVersion.value("plugin", "");
    UnrealEmitOptions emitOptions;
    emitOptions.pluginVersion = pluginVersion.value("pluginVersion", "");
    emitOptions.renames = options.renames;
    if (pluginId.empty() || emitOptions.pluginVersion.empty()) {
        err << "version/plugin-version.json needs non-empty \"plugin\" and \"pluginVersion\"\n";
        return kExitInputError;
    }

    SchemaModel model;
    std::string error;
    if (!buildModel(schema, pluginId, model, error)) {
        err << "Schema error: " << error << "\n";
        return kExitInputError;
    }
    std::vector<EmittedFile> files;
    if (!emitUnreal(model, emitOptions, files, error)) {
        err << "Emitter error: " << error << "\n";
        return kExitInputError;
    }

    // The generated directories belong to the generator: anything else in them is stale.
    std::set<fs::path> expected;
    for (const auto& file : files) {
        expected.insert((outputRoot / file.path).lexically_normal());
    }
    std::vector<fs::path> extra;
    for (const char* dir : {kUnrealPublicGeneratedDir, kUnrealPrivateGeneratedDir}) {
        const fs::path full = outputRoot / dir;
        if (!fs::is_directory(full)) {
            continue;
        }
        for (const auto& entry : fs::directory_iterator(full)) {
            if (entry.is_regular_file() && !expected.count(entry.path().lexically_normal())) {
                extra.push_back(entry.path());
            }
        }
    }
    std::sort(extra.begin(), extra.end());

    const size_t publicCount = model.publicMethods().size();
    if (options.check) {
        std::vector<std::string> stale;
        for (const auto& file : files) {
            std::string existing;
            if (!readText(outputRoot / file.path, existing) || existing != file.content) {
                stale.push_back(file.path);
            }
        }
        for (const auto& path : extra) {
            stale.push_back(fs::relative(path, outputRoot).string() + " (not generated)");
        }
        if (!stale.empty()) {
            err << "Generated files are stale; run scripts/codegen/run.sh:\n";
            for (const auto& s : stale) {
                err << "  " << s << "\n";
            }
            return kExitStale;
        }
        out << "Generated files are up to date (" << publicCount << " public methods)\n";
        return kExitOk;
    }

    for (const auto& file : files) {
        const fs::path path = outputRoot / file.path;
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        std::string existing;
        if (readText(path, existing) && existing == file.content) {
            continue;
        }
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        if (!stream) {
            err << "Cannot write " << path.string() << "\n";
            return kExitInputError;
        }
        stream << file.content;
        out << "Wrote " << file.path << "\n";
    }
    for (const auto& path : extra) {
        std::error_code ec;
        fs::remove(path, ec);
        out << "Removed stale " << fs::relative(path, outputRoot).string() << "\n";
    }
    out << "Schema " << model.schemaVersion << ": " << publicCount << " public methods, "
        << (model.methods.size() - publicCount) << " internal, " << model.hiddenMethods.size() << " hidden for "
        << pluginId << "\n";
    return kExitOk;
}

} // namespace afcodegen
