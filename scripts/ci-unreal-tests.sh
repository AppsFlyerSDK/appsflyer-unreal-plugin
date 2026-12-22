#!/usr/bin/env bash
# Builds the Demo editor (Mac, Development) and runs the AppsFlyer Automation tests.
# Full logs go to LOG_DIR; stdout gets only the build result and one line per test, so the CI
# log shows no machine paths or engine output.
#
# Usage: scripts/ci-unreal-tests.sh
# Env:   UE_ROOT (default /Users/Shared/Epic Games/UE_5.7), LOG_DIR (default $RUNNER_TEMP or /tmp)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}"
UPROJECT="$ROOT/UE_5.1_Demo/Demo/Demo.uproject"
LOG_DIR="${LOG_DIR:-${RUNNER_TEMP:-/tmp}}"
mkdir -p "$LOG_DIR"
BUILD_LOG="$LOG_DIR/unreal-editor-build.log"
TEST_LOG="$LOG_DIR/unreal-automation.log"

echo "Building DemoEditor (Mac Development)"
if ! "$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" DemoEditor Mac Development -project="$UPROJECT" > "$BUILD_LOG" 2>&1; then
    echo "error: editor build failed. Errors:" >&2
    grep -E ': error|error [A-Z]+[0-9]+' "$BUILD_LOG" | sed "s#$ROOT/##g" | tail -20 >&2 || true
    exit 1
fi
echo "Editor build succeeded"

echo "Running Automation tests: AppsFlyer"
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" "$UPROJECT" -ExecCmds="Automation RunTests AppsFlyer; Quit" \
    -unattended -nullrhi -nosplash -nosound -stdout -testexit="Automation Test Queue Empty" > "$TEST_LOG" 2>&1 || true

results="$(grep -oE 'Result=\{[A-Za-z]+\} Name=\{[^}]*\} Path=\{[^}]*\}' "$TEST_LOG" | sed -E 's/Result=\{([A-Za-z]+)\} Name=\{[^}]*\} Path=\{([^}]*)\}/\1 \2/' || true)"
printf '%s\n' "$results"
total="$(printf '%s\n' "$results" | grep -c . || true)"
passed="$(printf '%s\n' "$results" | grep -c '^Success ' || true)"
exit_line="$(grep -o 'TEST COMPLETE. EXIT CODE: [0-9-]*' "$TEST_LOG" | tail -1 || true)"
echo "Automation: $passed/$total passed (${exit_line:-no exit code})"

if [[ "$total" -eq 0 || "$passed" -ne "$total" || "$exit_line" != "TEST COMPLETE. EXIT CODE: 0" ]]; then
    echo "error: Automation tests failed" >&2
    exit 1
fi
