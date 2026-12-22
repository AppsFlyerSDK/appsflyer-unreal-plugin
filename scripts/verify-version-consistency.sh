#!/usr/bin/env bash
# Checks that every version pin in the repo matches version/plugin-version.json.
# Prints "ok <surface>: <version>" per pin, names each mismatch, exits 1 on any mismatch.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

PV_JSON="version/plugin-version.json"
command -v jq >/dev/null 2>&1 || { echo "::error::jq is required"; exit 1; }
[[ -f "$PV_JSON" ]] || { echo "::error::Missing $PV_JSON"; exit 1; }

field() { jq -r --arg k "$1" '.[$k] // empty' "$PV_JSON"; }
PLUGIN="$(field pluginVersion)"
IOS_RPC="$(field iosRpcVersion)"
IOS_FW="$(field iosFrameworkVersion)"
AND_BOM="$(field androidSdkBomVersion)"
AND_RPC="$(field androidRpcVersion)"
SCHEMA_VER="$(field rpcSchemaVersion)"
for v in PLUGIN IOS_RPC IOS_FW AND_BOM AND_RPC SCHEMA_VER; do
  [[ -n "${!v}" ]] || { echo "::error::$PV_JSON is missing a field ($v)"; exit 1; }
done

fail=0
check() {
  local label="$1" expected="$2" actual="$3"
  if [[ "$actual" == "$expected" ]]; then
    echo "ok  $label: $actual"
  else
    echo "::error::$label: expected '$expected', got '${actual:-<none>}'"
    fail=1
  fi
}

# Plugin version.
check ".uplugin VersionName" "$PLUGIN" "$(jq -r '.VersionName' AppsFlyerSDK/AppsFlyerSDK.uplugin)"
check "AppsFlyerPluginMetadata.h" "$PLUGIN" \
  "$(sed -nE 's/.*AppsFlyerPluginVersion\[\][[:space:]]*=[[:space:]]*"([^"]+)".*/\1/p' AppsFlyerSDK/Source/AppsFlyerSDK/Public/Generated/AppsFlyerPluginMetadata.h | head -1)"
check "README.md version line" "v$PLUGIN" "$(grep -m1 -E '^v[0-9]+\.[0-9]+\.[0-9]+' README.md || true)"

# iOS.
IOS_JSON="version/ios-versions.json"
check "ios-versions appsflyerAppleRpc" "$IOS_RPC" "$(jq -r '.appsflyerAppleRpc' "$IOS_JSON")"
check "ios-versions appsflyerFramework" "$IOS_FW" "$(jq -r '.appsflyerFramework' "$IOS_JSON")"
check "ios-versions appsflyerAppleRpcUrl version" "$IOS_RPC" \
  "$(jq -r '.appsflyerAppleRpcUrl' "$IOS_JSON" | sed -nE 's#.*/releases/download/([^/]+)/.*#\1#p')"
check "ios-versions appsflyerFrameworkUrl version" "$IOS_FW" \
  "$(jq -r '.appsflyerFrameworkUrl' "$IOS_JSON" | sed -nE 's#.*/releases/download/([^/]+)/.*#\1#p')"

# Android.
AND_JSON="version/android-sdk-versions.json"
check "android-sdk-versions BOM" "$AND_BOM" "$(jq -r '.appsflyerAndroidSdkBom' "$AND_JSON")"
check "android-sdk-versions bridge" "$AND_RPC" "$(jq -r '.appsflyerAndroidPluginBridge' "$AND_JSON")"
gradle_pin() { grep -m1 -E "$2:[0-9]" "$1" | sed -nE "s/.*$2:([^'\"]+)['\"].*/\1/p"; }
UPL="AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml"
check "UPL BOM" "$AND_BOM" "$(gradle_pin "$UPL" af-android-sdk-bom)"
check "UPL bridge" "$AND_RPC" "$(gradle_pin "$UPL" af-android-plugin-bridge)"
BRIDGE_GRADLE="android-bridge/build.gradle"
check "android-bridge BOM" "$AND_BOM" "$(gradle_pin "$BRIDGE_GRADLE" af-android-sdk-bom)"
check "android-bridge bridge" "$AND_RPC" "$(gradle_pin "$BRIDGE_GRADLE" af-android-plugin-bridge)"

# RPC schema.
check "schema/rpc-schema.version" "$SCHEMA_VER" "$(tr -d '[:space:]' < schema/rpc-schema.version)"
check "schema JSON schemaVersion" "$SCHEMA_VER" "$(jq -r '.schemaVersion // empty' schema/appsflyer-plugins-rpc-schema.json)"

# Release notes: a warning only, the section is written before the release.
if ! head -40 RELEASENOTES.md | grep -qE "^#+[[:space:]]+${PLUGIN//./\\.}[[:space:]]*$"; then
  echo "::warning::RELEASENOTES.md: no heading for $PLUGIN in the first 40 lines"
fi

[[ "$fail" -eq 0 ]] || exit 1
echo "All version pins match $PV_JSON ($PLUGIN)"
