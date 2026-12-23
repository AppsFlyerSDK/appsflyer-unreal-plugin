#!/usr/bin/env bash
# Sets the plugin and native SDK versions everywhere they are pinned (RC prep and promote).
#
# Usage:
#   ./scripts/update-plugin-versions.sh <plugin_version> <ios_rpc> <ios_framework> <android_bom> [android_rpc]
#
# android_rpc omitted or "none": read af-android-plugin-bridge from the BOM POM.
# A new iOS version downloads the xcframeworks: version/ios-versions.json gets the new URLs and
# SHA-256, and scripts/fetch-ios-frameworks.sh writes AppsFlyerSDK/Source/ThirdParty/iOS/*.zip.
# For an RC version with no release-notes section yet, adds an empty "### <version>" heading.
# Ends with scripts/verify-version-consistency.sh.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

PLUGIN="${1:?plugin version}"
IOS_RPC="${2:?ios rpc version}"
IOS_FW="${3:?ios framework version}"
AND_BOM="${4:?android bom version}"
AND_RPC_INPUT="${5:-none}"

VERSION_RE='^[0-9]+\.[0-9]+\.[0-9]+$'
[[ "$PLUGIN" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-rc[0-9]+)?$ ]] || { echo "::error::bad plugin version: $PLUGIN"; exit 1; }
for v in "$IOS_RPC" "$IOS_FW" "$AND_BOM"; do
  [[ "$v" =~ $VERSION_RE ]] || { echo "::error::bad SDK version: $v"; exit 1; }
done
command -v jq >/dev/null 2>&1 || { echo "::error::jq required"; exit 1; }

if [[ "$AND_RPC_INPUT" == "none" || -z "$AND_RPC_INPUT" ]]; then
  AND_BRIDGE="$("$ROOT/scripts/resolve-android-rpc-from-bom.sh" "$AND_BOM")"
else
  AND_BRIDGE="$AND_RPC_INPUT"
fi
[[ "$AND_BRIDGE" =~ $VERSION_RE ]] || { echo "::error::bad bridge version: $AND_BRIDGE"; exit 1; }

# sed -i that works on macOS and Linux.
sedi() { sed -i.bak -E "$1" "$2" && rm -f "$2.bak"; }
# Rewrites a json file with jq and keeps its trailing newline as it was.
jq_write() {
  local f="$1"; shift
  jq "$@" "$f" > "$f.tmp"
  if [ -n "$(tail -c1 "$f")" ]; then printf '%s' "$(cat "$f.tmp")" > "$f.tmp2"; mv "$f.tmp2" "$f.tmp"; fi
  mv "$f.tmp" "$f"
}

# version/plugin-version.json: the source the checks compare against.
jq_write version/plugin-version.json --arg p "$PLUGIN" --arg ir "$IOS_RPC" --arg if "$IOS_FW" \
  --arg ab "$AND_BOM" --arg ar "$AND_BRIDGE" \
  '.pluginVersion = $p | .iosRpcVersion = $ir | .iosFrameworkVersion = $if | .androidSdkBomVersion = $ab | .androidRpcVersion = $ar'

# Plugin version.
sedi "s/(\"VersionName\":[[:space:]]*\")[^\"]+\"/\1${PLUGIN}\"/" AppsFlyerSDK/AppsFlyerSDK.uplugin
sedi "s/^v[0-9]+\.[0-9]+\.[0-9]+(-rc[0-9]+)?([[:space:]]*)$/v${PLUGIN}\2/" README.md
"$ROOT/scripts/codegen/run.sh" > /dev/null   # AppsFlyerPluginMetadata.h

# Android.
jq_write version/android-sdk-versions.json --arg b "$AND_BOM" --arg r "$AND_BRIDGE" \
  '.appsflyerAndroidSdkBom = $b | .appsflyerAndroidPluginBridge = $r'
for f in AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml android-bridge/build.gradle docs/Android.md; do
  sedi "s/(af-android-sdk-bom:)[0-9]+\.[0-9]+\.[0-9]+/\1${AND_BOM}/g" "$f"
  sedi "s/(af-android-plugin-bridge:)[0-9]+\.[0-9]+\.[0-9]+/\1${AND_BRIDGE}/g" "$f"
done
sedi "s/(\`com\.appsflyer:af-android-sdk\` )[0-9]+\.[0-9]+\.[0-9]+/\1${AND_BOM}/" docs/Android.md

# iOS: new URLs, checksums and xcframework zips when a version changes.
IOS_JSON=version/ios-versions.json
OLD_IOS_RPC="$(jq -r '.appsflyerAppleRpc' "$IOS_JSON")"
OLD_IOS_FW="$(jq -r '.appsflyerFramework' "$IOS_JSON")"
if [[ "$OLD_IOS_RPC" != "$IOS_RPC" || "$OLD_IOS_FW" != "$IOS_FW" ]]; then
  tmp="$(mktemp -d)"
  trap 'rm -rf "$tmp"' EXIT
  rpc_url="https://github.com/AppsFlyerSDK/appsflyer-apple-rpc/releases/download/${IOS_RPC}/AppsFlyerRPC-dynamic.xcframework.zip"
  fw_url="https://github.com/AppsFlyerSDK/AppsFlyerFramework/releases/download/${IOS_FW}/AppsFlyerLib-Dynamic.xcframework.zip"
  curl -fsSL -o "$tmp/rpc.zip" "$rpc_url" || { echo "::error::cannot download $rpc_url"; exit 1; }
  curl -fsSL -o "$tmp/fw.zip" "$fw_url" || { echo "::error::cannot download $fw_url"; exit 1; }
  jq_write "$IOS_JSON" --arg r "$IOS_RPC" --arg f "$IOS_FW" --arg ru "$rpc_url" --arg fu "$fw_url" \
    --arg rs "$(shasum -a 256 "$tmp/rpc.zip" | cut -d' ' -f1)" --arg fs "$(shasum -a 256 "$tmp/fw.zip" | cut -d' ' -f1)" \
    '.appsflyerAppleRpc = $r | .appsflyerFramework = $f | .appsflyerAppleRpcUrl = $ru | .appsflyerFrameworkUrl = $fu | .appsflyerAppleRpcSha256 = $rs | .appsflyerFrameworkSha256 = $fs'
  "$ROOT/scripts/fetch-ios-frameworks.sh"
fi
sedi "s/(\`AppsFlyerLib\.xcframework\` )[0-9]+\.[0-9]+\.[0-9]+/\1${IOS_FW}/" docs/iOS.md
sedi "s/(\`AppsFlyerRPC\.xcframework\` )[0-9]+\.[0-9]+\.[0-9]+/\1${IOS_RPC}/" docs/iOS.md

# Version lines that name the current SDKs.
sedi "s/(Android SDK )[0-9]+\.[0-9]+\.[0-9]+( and iOS \`AppsFlyerLib\` )[0-9]+\.[0-9]+\.[0-9]+/\1${AND_BOM}\2${IOS_FW}/" README.md
sedi "s/(AppsFlyer Android SDK \*\*)[0-9]+\.[0-9]+\.[0-9]+(\*\* \(BOM\) with the AppsFlyer plugin bridge )[0-9]+\.[0-9]+\.[0-9]+/\1${AND_BOM}\2${AND_BRIDGE}/" README.md
sedi "s/(\`AppsFlyerLib\` \*\*)[0-9]+\.[0-9]+\.[0-9]+(\*\* with \`AppsFlyerRPC\` )[0-9]+\.[0-9]+\.[0-9]+/\1${IOS_FW}\2${IOS_RPC}/" README.md
sedi "s/(Android SDK and iOS \`AppsFlyerLib\` )[0-9]+\.[0-9]+\.[0-9]+/\1${IOS_FW}/" docs/API.md
sedi "s/(AppsFlyer Android SDK )[0-9]+\.[0-9]+\.[0-9]+( \(BOM\) and iOS \`AppsFlyerLib\` )[0-9]+\.[0-9]+\.[0-9]+(, with the AppsFlyer RPC bridge )[0-9]+\.[0-9]+\.[0-9]+/\1${AND_BOM}\2${IOS_FW}\3${IOS_RPC}/" docs/Installation.md

# Release notes: an RC with no section yet gets an empty heading to fill in.
if [[ "$PLUGIN" =~ ^([0-9]+\.[0-9]+\.[0-9]+)-rc[0-9]+$ ]]; then
  python3 -I - "$PLUGIN" "${BASH_REMATCH[1]}" RELEASENOTES.md <<'PY'
import re, sys
version, base, path = sys.argv[1:4]
raw = open(path, "rb").read().decode("utf-8")
nl = "\r\n" if "\r\n" in raw else "\n"
headings = {m.group(1) for m in re.finditer(r"^#+[ \t]+(\S+)[ \t]*\r?$", raw, re.M)}
if version in headings or base in headings:
    sys.exit(0)
title = "# Release Notes" + nl
if not raw.startswith(title):
    sys.exit("RELEASENOTES.md: missing '# Release Notes' title")
raw = raw.replace(title, title + nl + "### " + version + nl, 1)
open(path, "wb").write(raw.encode("utf-8"))
print(f"RELEASENOTES.md: added ### {version}")
PY
fi

"$ROOT/scripts/verify-version-consistency.sh"
