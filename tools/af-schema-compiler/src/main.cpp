// af-schema-compiler: generates the Unreal plugin API from the AppsFlyer plugins RPC schema.
//
//   af-schema-compiler --repo-root <path> [--output-root <path>] [--check]

#include "app/compiler_app.hpp"

#include <cstring>
#include <iostream>

int main(int argc, char** argv) {
    afcodegen::CompilerOptions options;
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        if (std::strcmp(arg, "--repo-root") == 0 && i + 1 < argc) {
            options.repoRoot = argv[++i];
        } else if (std::strcmp(arg, "--output-root") == 0 && i + 1 < argc) {
            options.outputRoot = argv[++i];
        } else if (std::strcmp(arg, "--check") == 0) {
            options.check = true;
        } else {
            std::cerr << "Usage: af-schema-compiler --repo-root <path> [--output-root <path>] [--check]\n";
            return afcodegen::kExitInputError;
        }
    }
    if (options.repoRoot.empty()) {
        std::cerr << "--repo-root is required\n";
        return afcodegen::kExitInputError;
    }
    return afcodegen::runCompiler(options, std::cout, std::cerr);
}
