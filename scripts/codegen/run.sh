#!/usr/bin/env bash
# Builds tools/af-schema-compiler and regenerates the Unreal sources from schema/.
#   scripts/codegen/run.sh           write Public/Generated and Private/Generated
#   scripts/codegen/run.sh --check   exit 3 if the committed outputs are stale
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="${ROOT}/tools/af-schema-compiler/build"

cmake -S "${ROOT}/tools/af-schema-compiler" -B "${BUILD}" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "${BUILD}" --target af-schema-compiler -j >/dev/null
exec "${BUILD}/af-schema-compiler" --repo-root "${ROOT}" "$@"
