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
#   ANDROID_HOME    Android SDK, for adb and the emulator (default ~/Library/Android/sdk)
#   ANDROID_TARGET  emulator (default) or device (the phone connected by USB)
#   AF_E2E_AVD      emulator AVD (default af-unreal-e2e; created from AF_E2E_AVD_IMAGE if missing)
#   AF_E2E_AVD_IMAGE  system image for a new AVD (default system-images;android-35;google_apis_playstore;arm64-v8a)
#   AF_E2E_EMULATOR_PORT  console port (default 5584, so the emulator is emulator-5584)
#
# The emulator starts headless with wiped data, so every run is a fresh install, and only it gets
# the adb commands (ANDROID_SERIAL), even with a phone connected. It is shut down on exit.
# It renders on the Mac GPU (-gpu host, no window): on SwiftShader, Unreal hangs in Vulkan RHI init.
#   AF_E2E_EMULATOR_GPU  emulator -gpu mode (default host)
#   IOS_TARGET      mac (default, as in ios-e2e.yml) or device (the iPhone connected by USB). mac: the same arm64 build run
#                   natively on this Apple silicon Mac ("Designed for iPad", as BuildCookRun
#                   -macnative makes it). A fresh install deletes the app's data container, which
#                   needs Full Disk Access for the runner.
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
ANDROID_TARGET="${ANDROID_TARGET:-emulator}"
if [[ "$PLATFORM" == "android" && "$ANDROID_TARGET" != "emulator" && "$ANDROID_TARGET" != "device" ]]; then
    echo "error: ANDROID_TARGET must be emulator or device" >&2
    exit 2
fi
AVD="${AF_E2E_AVD:-af-unreal-e2e}"
AVD_IMAGE="${AF_E2E_AVD_IMAGE:-system-images;android-35;google_apis_playstore;arm64-v8a}"
EMU_PORT="${AF_E2E_EMULATOR_PORT:-5584}"
[[ "$AVD" =~ ^[A-Za-z0-9._-]+$ ]] || { echo "error: bad AF_E2E_AVD" >&2; exit 2; }
[[ "$AVD_IMAGE" =~ ^system-images\;[A-Za-z0-9._-]+\;[A-Za-z0-9._-]+\;[A-Za-z0-9._-]+$ ]] || { echo "error: bad AF_E2E_AVD_IMAGE" >&2; exit 2; }
[[ "$EMU_PORT" =~ ^[0-9]+$ && $((EMU_PORT % 2)) -eq 0 && EMU_PORT -ge 5554 && EMU_PORT -le 5682 ]] \
    || { echo "error: AF_E2E_EMULATOR_PORT must be an even port from 5554 to 5682" >&2; exit 2; }
IOS_TARGET="${IOS_TARGET:-mac}"
if [[ "$PLATFORM" == "ios" && "$IOS_TARGET" != "device" && "$IOS_TARGET" != "mac" ]]; then
    echo "error: IOS_TARGET must be device or mac" >&2
    exit 2
fi
USE_EMULATOR=false
[[ "$PLATFORM" == "android" && "${RUN_SCENARIOS:-true}" != "false" && "$ANDROID_TARGET" == "emulator" ]] && USE_EMULATOR=true
[[ -n "${RUN_DIR:-}" ]] || { echo "error: RUN_DIR is not set" >&2; exit 2; }
mkdir -p "$RUN_DIR"
chmod 700 "$RUN_DIR"
SDK="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
export PATH="$SDK/platform-tools:$PATH"

STAYON=false
EMU_PID=""
cleanup() {
    if [[ "$STAYON" == true ]]; then
        adb shell svc power stayon false >/dev/null 2>&1 || true
    fi
    if [[ -n "$EMU_PID" ]]; then
        adb -s "emulator-$EMU_PORT" emu kill >/dev/null 2>&1 || true
        for _ in $(seq 1 30); do kill -0 "$EMU_PID" 2>/dev/null || break; sleep 1; done
        kill "$EMU_PID" 2>/dev/null || true
    fi
    if [[ "$PLATFORM" == "ios" && "$IOS_TARGET" == "mac" ]]; then
        pkill -f "/Wrapper/Demo.app/Demo" 2>/dev/null || true
    fi
    "$ROOT/scripts/ue-prepare-qa-env.sh" --clean >/dev/null
    [[ -f "$PACKAGES/BuildCookRun-e2e.log" ]] && cp "$PACKAGES/BuildCookRun-e2e.log" "$RUN_DIR/" || true
    rm -rf "$PACKAGES"
}
trap cleanup EXIT

if [[ "$USE_EMULATOR" == true ]]; then
    # Start the emulator now: it boots while the package builds.
    export ANDROID_SERIAL="emulator-$EMU_PORT"
    if adb devices | grep -q "^$ANDROID_SERIAL"; then
        echo "error: $ANDROID_SERIAL is already running; stop it or set AF_E2E_EMULATOR_PORT" >&2
        exit 1
    fi
    if ! "$SDK/emulator/emulator" -list-avds | grep -qx "$AVD"; then
        echo "creating the AVD $AVD from $AVD_IMAGE"
        [[ -d "$SDK/$(tr ';' '/' <<< "$AVD_IMAGE")" ]] || { echo "error: $AVD_IMAGE is not installed (sdkmanager \"$AVD_IMAGE\")" >&2; exit 1; }
        echo no | "$SDK/cmdline-tools/latest/bin/avdmanager" create avd -n "$AVD" -k "$AVD_IMAGE" -d pixel_6 > "$RUN_DIR/avd-create.txt" 2>&1 \
            || { echo "error: avdmanager failed; see RUN_DIR/avd-create.txt" >&2; exit 1; }
    fi
    echo "starting the emulator $AVD ($ANDROID_SERIAL)"
    "$SDK/emulator/emulator" -avd "$AVD" -port "$EMU_PORT" -no-window -no-audio -no-boot-anim \
        -wipe-data -no-snapshot -gpu "${AF_E2E_EMULATOR_GPU:-host}" > "$RUN_DIR/emulator.log" 2>&1 &
    EMU_PID=$!
elif [[ "$PLATFORM" == "android" && "${RUN_SCENARIOS:-true}" != "false" ]]; then
    # Keep the phone awake from the start: the package build takes about 15 minutes.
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
if [[ "$PLATFORM" == "ios" && "$IOS_TARGET" == "mac" ]]; then
    sh "${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}/Engine/Build/BatchFiles/Mac/MakeMacNative.sh" \
        "$ROOT/$PACKAGES" "$ROOT/$PACKAGES/iOSonMac" Demo.app
    echo "wrapped for this Mac: $PACKAGES/iOSonMac/Demo.app"
fi

if [[ "${RUN_SCENARIOS:-true}" == "false" ]]; then
    echo "RUN_SCENARIOS=false: build only"
    exit 0
fi

if [[ "$USE_EMULATOR" == true ]]; then
    echo "waiting for the emulator to boot"
    booted=false
    for _ in $(seq 1 60); do
        kill -0 "$EMU_PID" 2>/dev/null || { echo "error: the emulator exited; see RUN_DIR/emulator.log" >&2; exit 1; }
        if [[ "$(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" == "1" ]]; then booted=true; break; fi
        sleep 5
    done
    [[ "$booted" == true ]] || { echo "error: the emulator did not boot in 5 minutes" >&2; exit 1; }
    adb shell wm dismiss-keyguard >/dev/null 2>&1 || true
    # The emulator's default log buffer holds well under a second of boot noise: the runner reads logcat.
    adb logcat -G 16M
    # A fresh image floods logcat (Play services setup): read the whole buffer, not the last 8000 lines.
    export ANDROID_LOGCAT_TAIL_LINES="${ANDROID_LOGCAT_TAIL_LINES:-200000}"
    adb shell svc power stayon true >/dev/null 2>&1 || true
    echo "emulator ready"
elif [[ "$PLATFORM" == "android" ]]; then
    # A locked phone does not run the app: wait up to 5 minutes for it to be unlocked.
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
if [[ "$PLATFORM" == "ios" ]]; then
    if [[ "$IOS_TARGET" == "mac" ]]; then args+=(--ios-mac); else args+=(--ios-device auto); fi
fi
[[ -n "${SCENARIO_PHASE:-}" ]] && args+=(--phase "$SCENARIO_PHASE")
echo "Running $PLAN_FILE${SCENARIO_PHASE:+ ($SCENARIO_PHASE)}"
"$ROOT/scripts/af-scenario-runner.sh" "${args[@]}" > "$RUN_DIR/runner-output.txt" 2>&1 || true

if [[ ! -f "$RUN_DIR/latest.json" ]]; then
    # The runner stopped before writing a report: its own errors carry no check evidence.
    echo "### E2E $PLATFORM: no report"
    sed 's/\x1b\[[0-9;]*m//g' "$RUN_DIR/runner-output.txt" | grep '^\[FAIL\]' | tail -3 || true
    exit 1
fi

summary="$(mktemp)"
status=0
"$ROOT/scripts/ci-e2e-summary.sh" "$RUN_DIR/latest.json" > "$summary" || status=$?
cat "$summary"
[[ -n "${GITHUB_STEP_SUMMARY:-}" ]] && cat "$summary" >> "$GITHUB_STEP_SUMMARY"
rm -f "$summary"
exit "$status"
