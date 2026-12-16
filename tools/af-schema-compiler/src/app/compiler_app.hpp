// Command-line flow of af-schema-compiler, callable from tests.

#pragma once

#include <iosfwd>
#include <map>
#include <string>

namespace afcodegen {

struct CompilerOptions {
    std::string repoRoot;    // reads schema/, version/ from here
    std::string outputRoot;  // writes generated files under here; defaults to repoRoot
    bool check = false;      // compare instead of write; non-zero exit when stale
    std::map<std::string, std::string> renames;
};

enum ExitCode {
    kExitOk = 0,
    kExitInputError = 1,
    kExitVersionMismatch = 2,
    kExitStale = 3,
};

int runCompiler(const CompilerOptions& options, std::ostream& out, std::ostream& err);

} // namespace afcodegen
