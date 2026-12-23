#!/usr/bin/env bash
# Builds and runs the headless RPC core tests (tests/rpc-core). No Unreal Engine needed.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${ROOT}/tests/rpc-core/build"

cmake -S "${ROOT}/tests/rpc-core" -B "${BUILD}" -DCMAKE_BUILD_TYPE=Debug >/dev/null
cmake --build "${BUILD}" -j
exec "${BUILD}/af-rpc-core-tests"
