#!/usr/bin/env bash
# One E2E job on the self-hosted runner: builds the QA Demo package, runs a test plan on the
# connected device and prints a summary that is safe for a public CI log.
#
# Usage: scripts/ci-e2e.sh android|ios
# Env:
#   RUN_DIR         required: folder on the runner for logs and reports (kept after the job)
#   ENV_FILE        QA credentials (DEV_KEY, APP_ID); used for the build only, then unset
#   PLAN            e2e (default: .af-e2e/test-plan.json) or smoke (.af-smoke/rc-test-plan.json)
#   SCENARIO_PHASE  run one phase only, for example phase_7
#   RUN_SCENARIOS   false builds the package and stops
#   ANDROID_HOME    Android SDK, for adb (default ~/Library/Android/sdk)
#
# The device output (runner log, report JSON, phase logs) holds device identifiers and stays in
# RUN_DIR. stdout gets the build result and pass/fail per check. On exit the QA credentials file
# and the package, which contains them, are removed.
set -euo pipefail

PLATFORM="${1:-}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

case "$PLATFORM" in
    android) PACKAGES="UE_5.1_Demo/Demo/Saved/Packages/Android" ;;
    ios)     PACKAGES="UE_5.1_Demo/Demo/Saved/Packages/IOS" ;;
    *) echo "usage: $0 android|ios" >&2; exit 2 ;;
esac
case "${PLAN:-e2e}" in
    e2e)   PLAN_FILE=".af-e2e/test-plan.json" ;;
    smoke) PLAN_FILE=".af-smoke/rc-test-plan.json" ;;
    *) echo "error: PLAN must be e2e or smoke" >&2; exit 2 ;;
esac
if [[ -n "${SCENARIO_PHASE:-}" && ! "$SCENARIO_PHASE" =~ ^phase_[0-9]+$ ]]; then
    echo "error: SCENARIO_PHASE must look like phase_7" >&2
    exit 2
fi
[[ -n "${RUN_DIR:-}" ]] || { echo "error: RUN_DIR is not set" >&2; exit 2; }
mkdir -p "$RUN_DIR"
chmod 700 "$RUN_DIR"
export PATH="${ANDROID_HOME:-$HOME/Library/Android/sdk}/platform-tools:$PATH"

STAYON=false
cleanup() {
    if [[ "$STAYON" == true ]]; then
        adb shell svc power stayon false >/dev/null 2>&1 || true
    fi
    "$ROOT/scripts/ue-prepare-qa-env.sh" --clean >/dev/null
    [[ -f "$PACKAGES/BuildCookRun-e2e.log" ]] && cp "$PACKAGES/BuildCookRun-e2e.log" "$RUN_DIR/" || true
    rm -rf "$PACKAGES"
}
trap cleanup EXIT

# Keep the phone awake from the start: the package build takes about 15 minutes.
if [[ "$PLATFORM" == "android" && "${RUN_SCENARIOS:-true}" != "false" ]]; then
    adb shell svc power stayon usb
    STAYON=true
fi

echo "Building the $PLATFORM QA package"
if ! "$ROOT/scripts/ue-build-e2e.sh" "$PLATFORM" > "$RUN_DIR/ue-build-e2e.txt" 2>&1; then
    echo "error: the $PLATFORM package build failed; logs are on the runner in RUN_DIR" >&2
    exit 1
fi
unset ENV_FILE
echo "$PLATFORM package built"

if [[ "${RUN_SCENARIOS:-true}" == "false" ]]; then
    echo "RUN_SCENARIOS=false: build only"
    exit 0
fi

# A locked phone does not run the app: wait up to 5 minutes for it to be unlocked.
if [[ "$PLATFORM" == "android" ]]; then
    for _ in $(seq 1 30); do
        adb shell dumpsys window policy 2>/dev/null | grep -q 'showing=true' || break
        echo "waiting for the Android phone to be unlocked"
        sleep 10
    done
    if adb shell dumpsys window policy 2>/dev/null | grep -q 'showing=true'; then
        echo "error: the Android phone is locked; unlock it and run again" >&2
        exit 1
    fi
fi

args=(--platform "$PLATFORM" --plan "$PLAN_FILE" --report-dir "$RUN_DIR")
[[ "$PLATFORM" == "ios" ]] && args+=(--ios-device auto)
[[ -n "${SCENARIO_PHASE:-}" ]] && args+=(--phase "$SCENARIO_PHASE")
echo "Running $PLAN_FILE${SCENARIO_PHASE:+ ($SCENARIO_PHASE)}"
"$ROOT/scripts/af-scenario-runner.sh" "${args[@]}" > "$RUN_DIR/runner-output.txt" 2>&1 || true

summary="$(mktemp)"
status=0
"$ROOT/scripts/ci-e2e-summary.sh" "$RUN_DIR/latest.json" > "$summary" || status=$?
cat "$summary"
[[ -n "${GITHUB_STEP_SUMMARY:-}" ]] && cat "$summary" >> "$GITHUB_STEP_SUMMARY"
rm -f "$summary"
exit "$status"
