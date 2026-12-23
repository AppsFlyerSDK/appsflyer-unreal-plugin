#!/usr/bin/env bash
# Builds, cooks and packages the UE Demo for iOS, then installs it on the connected iPhone or iPad
# WITHOUT launching it, so a first launch can come from a OneLink / universal link (deferred deep
# link tests). Watch the run in Console.app, filtered on AF_DeepLink.
#
# Usage: scripts/ios-install-demo.sh [options]
#   --device <udid>   Install on this device. Default: the one connected iOS device.
#   --skip-build      Install the last package (Saved/Packages/IOS/Demo.app) without building.
#   --fresh           Uninstall the app first, so the next launch is a first launch.
#   --upgrade         Install over an installed app and keep its data.
#   -h, --help        Show this help.
# Without --fresh or --upgrade the script stops if the app is already on the device.
#
# Xcode: the build uses XCODE_BUILD (default Xcode 26.4, the version UE 5.7 builds with); the
# device commands use XCODE_DEVICE (default Xcode 27, needed for iOS 27 devices).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROJECT_DIR="$REPO_ROOT/UE_5.1_Demo/Demo"
UPROJECT="$PROJECT_DIR/Demo.uproject"
PACKAGE_DIR="$PROJECT_DIR/Saved/Packages/IOS"
APP="$PACKAGE_DIR/Demo.app"
ENTITLEMENTS="$PROJECT_DIR/Build/IOS/Resources/Demo.entitlements"
ENGINE_INI="$PROJECT_DIR/Config/DefaultEngine.ini"
RUN_UAT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}/Engine/Build/BatchFiles/RunUAT.sh"
XCODE_BUILD="${XCODE_BUILD:-/Applications/Xcode_26.4.app}"
XCODE_DEVICE="${XCODE_DEVICE:-/Applications/Xcode_27.app}"

DEVICE=""
SKIP_BUILD=0
INSTALLED_MODE="stop"

fail() { echo "error: $*" >&2; exit 1; }
step() { echo; echo "==> $*"; }
ok() { echo "    ok: $*"; }

usage() { sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --device) [[ $# -ge 2 ]] || fail "--device needs a UDID"; DEVICE="$2"; shift 2 ;;
        --skip-build) SKIP_BUILD=1; shift ;;
        --fresh) INSTALLED_MODE="fresh"; shift ;;
        --upgrade) INSTALLED_MODE="upgrade"; shift ;;
        -h|--help) usage; exit 0 ;;
        *) fail "unknown option $1 (see --help)" ;;
    esac
done

devicectl() { DEVELOPER_DIR="$XCODE_DEVICE/Contents/Developer" xcrun devicectl "$@"; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# ---------------------------------------------------------------------------------------------
step "Checking tools"
[[ -x /usr/bin/python3 ]] || fail "python3 not found"
[[ -d "$XCODE_BUILD" ]] || fail "build Xcode not found: $XCODE_BUILD (set XCODE_BUILD)"
[[ -d "$XCODE_DEVICE" ]] || fail "device Xcode not found: $XCODE_DEVICE (set XCODE_DEVICE)"
[[ -f "$UPROJECT" ]] || fail "project not found: $UPROJECT"
[[ $SKIP_BUILD -eq 1 || -x "$RUN_UAT" ]] || fail "RunUAT not found: $RUN_UAT (set UE_ROOT)"
ok "build with $(basename "$XCODE_BUILD"), install with $(basename "$XCODE_DEVICE")"

# Expected bundle id: BundleIdentifier in [/Script/IOSRuntimeSettings.IOSRuntimeSettings].
BUNDLE_ID="$(/usr/bin/python3 -I - "$ENGINE_INI" <<'EOF'
import sys
section = None
for line in open(sys.argv[1], encoding="utf-8-sig"):
    line = line.strip()
    if line.startswith("["):
        section = line
    elif section == "[/Script/IOSRuntimeSettings.IOSRuntimeSettings]" and line.startswith("BundleIdentifier="):
        print(line.split("=", 1)[1])
        break
EOF
)"
[[ -n "$BUNDLE_ID" ]] || fail "no BundleIdentifier in IOSRuntimeSettings of $ENGINE_INI"
ok "bundle id $BUNDLE_ID"

# ---------------------------------------------------------------------------------------------
step "Finding the device"
devicectl list devices --json-output "$TMP/devices.json" >/dev/null 2>&1 \
    || fail "devicectl list devices failed"
# Lines: udid<TAB>name<TAB>model<TAB>os<TAB>state, for physical iPhones and iPads only.
/usr/bin/python3 -I - "$TMP/devices.json" > "$TMP/devices.tsv" <<'EOF'
import json, sys
for d in json.load(open(sys.argv[1]))["result"]["devices"]:
    hw = d.get("hardwareProperties", {})
    if hw.get("reality") != "physical" or hw.get("platform") != "iOS":
        continue
    props = d.get("deviceProperties", {})
    conn = d.get("connectionProperties", {})
    state = "connected" if conn.get("tunnelState") == "connected" else conn.get("tunnelState") or "unknown"
    print("\t".join([hw.get("udid") or "", props.get("name") or "", hw.get("marketingName") or hw.get("deviceType") or "",
                     props.get("osVersionNumber") or "", state]))
EOF

if [[ -n "$DEVICE" ]]; then
    LINE="$(awk -F'\t' -v id="$DEVICE" '$1 == id' "$TMP/devices.tsv")"
    [[ -n "$LINE" ]] || fail "device $DEVICE is not known to devicectl"
else
    CONNECTED="$(awk -F'\t' '$5 == "connected"' "$TMP/devices.tsv")"
    COUNT="$(printf '%s' "$CONNECTED" | grep -c . || true)"
    if [[ "$COUNT" -eq 0 ]]; then
        echo "Known iOS devices:" >&2
        awk -F'\t' '{printf "    %s  %s (%s, iOS %s) - %s\n", $1, $2, $3, $4, $5}' "$TMP/devices.tsv" >&2
        fail "no connected iOS device. Connect and unlock it, and trust this Mac."
    elif [[ "$COUNT" -gt 1 ]]; then
        echo "Connected iOS devices:" >&2
        printf '%s\n' "$CONNECTED" | awk -F'\t' '{printf "    %s  %s (%s, iOS %s)\n", $1, $2, $3, $4}' >&2
        fail "more than one device connected: pick one with --device <udid>"
    fi
    LINE="$CONNECTED"
fi
IFS=$'\t' read -r DEVICE DEVICE_NAME DEVICE_MODEL DEVICE_OS DEVICE_STATE <<< "$LINE"
[[ "$DEVICE_STATE" == "connected" ]] || fail "$DEVICE_NAME ($DEVICE) is $DEVICE_STATE, not connected"
ok "$DEVICE_NAME, $DEVICE_MODEL, iOS $DEVICE_OS ($DEVICE)"

# ---------------------------------------------------------------------------------------------
if [[ $SKIP_BUILD -eq 0 ]]; then
    step "Building, cooking and packaging (takes a few minutes)"
    rm -rf "$APP"
    mkdir -p "$PACKAGE_DIR"
    LOG="$PACKAGE_DIR/BuildCookRun.log"
    if ! DEVELOPER_DIR="$XCODE_BUILD/Contents/Developer" "$RUN_UAT" BuildCookRun \
            -project="$UPROJECT" -platform=IOS -clientconfig=Development \
            -build -cook -stage -pak -package -archive -archivedirectory="$PACKAGE_DIR" \
            -unattended -utf8output > "$LOG" 2>&1; then
        grep -E "error|ERROR" "$LOG" | tail -15 >&2 || true
        fail "BuildCookRun failed, full log: $LOG"
    fi
    ok "log: $LOG"
fi

# ---------------------------------------------------------------------------------------------
step "Checking the package"
[[ -d "$APP" ]] || fail "no package at $APP (run without --skip-build)"
ok "$APP"

APP_BUNDLE_ID="$(/usr/libexec/PlistBuddy -c "Print CFBundleIdentifier" "$APP/Info.plist" 2>/dev/null || true)"
[[ "$APP_BUNDLE_ID" == "$BUNDLE_ID" ]] || fail "package bundle id is '$APP_BUNDLE_ID', expected '$BUNDLE_ID'"
ok "bundle id matches"

codesign --verify --strict "$APP" 2>/dev/null || fail "package signature is not valid"
codesign -d --entitlements :- "$APP" > "$TMP/signed.plist" 2>/dev/null || fail "cannot read the package entitlements"
domains() { /usr/bin/python3 -I -c 'import plistlib,sys; print(" ".join(sorted(plistlib.load(open(sys.argv[1],"rb")).get("com.apple.developer.associated-domains", []))))' "$1"; }
EXPECTED_DOMAINS="$(domains "$ENTITLEMENTS")"
SIGNED_DOMAINS="$(domains "$TMP/signed.plist")"
[[ "$SIGNED_DOMAINS" == "$EXPECTED_DOMAINS" ]] \
    || fail "signed associated domains '$SIGNED_DOMAINS' differ from Demo.entitlements '$EXPECTED_DOMAINS'"
ok "signed, associated domains: ${SIGNED_DOMAINS:-none}"

[[ -n "$(find "$APP" -name '*.pak' -print -quit)" ]] || fail "no cooked .pak in the package"
ok "cooked content present"

grep -q "AF_DeepLink" "$APP/Demo" || echo "    warning: no AF_DeepLink logs in the binary (old plugin build?)"

# ---------------------------------------------------------------------------------------------
step "Installing on $DEVICE_NAME"
devicectl device info apps --device "$DEVICE" --bundle-id "$BUNDLE_ID" --json-output "$TMP/apps.json" >/dev/null 2>&1 \
    || fail "cannot read the installed apps (is the device unlocked?)"
installed() { /usr/bin/python3 -I -c 'import json,sys; print(len(json.load(open(sys.argv[1]))["result"]["apps"]))' "$1"; }

if [[ "$(installed "$TMP/apps.json")" -gt 0 ]]; then
    case "$INSTALLED_MODE" in
        fresh)
            devicectl device uninstall app --device "$DEVICE" "$BUNDLE_ID" >/dev/null || fail "uninstall failed"
            ok "removed the installed app"
            ;;
        upgrade)
            ok "installing over the installed app (its data stays, so this is not a first launch)"
            ;;
        *)
            fail "$BUNDLE_ID is already on the device. Use --fresh for a first launch, or --upgrade to keep its data."
            ;;
    esac
fi

devicectl device install app --device "$DEVICE" "$APP" >/dev/null || fail "install failed"
devicectl device info apps --device "$DEVICE" --bundle-id "$BUNDLE_ID" --json-output "$TMP/apps.json" >/dev/null 2>&1 \
    && [[ "$(installed "$TMP/apps.json")" -gt 0 ]] || fail "install reported success, but the app is not on the device"
ok "installed, not launched"

echo
echo "Next: open Console.app, select $DEVICE_NAME, filter on AF_DeepLink and start streaming."
echo "Then tap the OneLink (direct deep link) or the app icon (deferred, if you tapped the link before installing)."
