#!/usr/bin/env bash
# Builds the QA Demo package that .af-e2e/test-plan.json installs:
#   android -> UE_5.1_Demo/Demo/Saved/Packages/Android/Demo-arm64.apk (data inside the APK, no OBB)
#   ios     -> UE_5.1_Demo/Demo/Saved/Packages/IOS/Demo.app (device build, signed with the project's team)
# Writes Content/AfQa/af-qa.env first (scripts/ue-prepare-qa-env.sh), so the package runs the QA auto-run.
#
# Usage: scripts/ue-build-e2e.sh android|ios
# Env:   UE_ROOT (default /Users/Shared/Epic Games/UE_5.7), XCODE_BUILD (iOS, default Xcode 26.4)
set -euo pipefail

PLATFORM="${1:-}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROJECT_DIR="$ROOT/UE_5.1_Demo/Demo"
UPROJECT="$PROJECT_DIR/Demo.uproject"
RUN_UAT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}/Engine/Build/BatchFiles/RunUAT.sh"

"$ROOT/scripts/ue-prepare-qa-env.sh"

case "$PLATFORM" in
    android)
        OUT="$PROJECT_DIR/Saved/Packages/Android"
        EXTRA=(-cookflavor=ASTC)
        ENV=()
        ;;
    ios)
        OUT="$PROJECT_DIR/Saved/Packages/IOS"
        EXTRA=()
        ENV=(DEVELOPER_DIR="${XCODE_BUILD:-/Applications/Xcode_26.4.app}/Contents/Developer")
        ;;
    *) echo "usage: $0 android|ios" >&2; exit 2 ;;
esac

mkdir -p "$OUT"
LOG="$OUT/BuildCookRun-e2e.log"
echo "building the $PLATFORM QA package (log: $LOG)"
if ! env ${ENV[@]+"${ENV[@]}"} "$RUN_UAT" BuildCookRun -project="$UPROJECT" -platform="$PLATFORM" ${EXTRA[@]+"${EXTRA[@]}"} \
        -clientconfig=Development -build -cook -stage -pak -package -archive -archivedirectory="$OUT" \
        -unattended -nop4 -utf8output > "$LOG" 2>&1; then
    grep -E "error|ERROR" "$LOG" | tail -20 >&2 || true
    echo "error: BuildCookRun failed, full log: $LOG" >&2
    exit 1
fi
echo "done: $OUT"
