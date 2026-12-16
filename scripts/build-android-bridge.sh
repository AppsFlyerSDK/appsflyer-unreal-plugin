#!/usr/bin/env bash
# Builds the engine RPC bridge AAR (android-bridge/), runs its JVM tests, and copies the AAR to
# AppsFlyerSDK/Source/ThirdParty/Android/, where AppsFlyer_UPL_Android.xml picks it up.
#
# Needs JDK 17 or later (JAVA_HOME) and the Android SDK (ANDROID_HOME, or ~/Library/Android/sdk).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BRIDGE_DIR="$REPO_ROOT/android-bridge"
OUT_DIR="$REPO_ROOT/AppsFlyerSDK/Source/ThirdParty/Android"
AAR_NAME="appsflyer-engine-rpc-bridge.aar"

ANDROID_SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Library/Android/sdk}}"
if [[ ! -d "$ANDROID_SDK" ]]; then
    echo "Android SDK not found. Set ANDROID_HOME." >&2
    exit 1
fi
if [[ ! -f "$BRIDGE_DIR/local.properties" ]]; then
    echo "sdk.dir=$ANDROID_SDK" > "$BRIDGE_DIR/local.properties"
fi

(cd "$BRIDGE_DIR" && ./gradlew --no-daemon -q test assembleRelease)

mkdir -p "$OUT_DIR"
cp "$BRIDGE_DIR/build/outputs/aar/appsflyer-engine-rpc-bridge-release.aar" "$OUT_DIR/$AAR_NAME"
echo "Engine RPC bridge AAR: $OUT_DIR/$AAR_NAME"
