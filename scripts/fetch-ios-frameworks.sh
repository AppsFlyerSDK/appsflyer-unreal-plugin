#!/usr/bin/env bash
# Downloads the iOS xcframeworks named in version/ios-versions.json, checks their SHA-256 (the
# checksums the SPM packages publish) and stores them in AppsFlyerSDK/Source/ThirdParty/iOS/ as
# <Name>.xcframework.zip. UnrealBuildTool unpacks a zip with that name and picks the slice itself.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSIONS="$REPO_ROOT/version/ios-versions.json"
OUT_DIR="$REPO_ROOT/AppsFlyerSDK/Source/ThirdParty/iOS"

field() {
    /usr/bin/python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))[sys.argv[2]])' "$VERSIONS" "$1"
}

# fetch <url> <sha256> <framework name>; the zip must hold <framework name>.xcframework/
fetch() {
    local url="$1" sha="$2" name="$3"
    local tmp
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' RETURN
    curl -fsSL -o "$tmp/download.zip" "$url"
    local actual
    actual="$(shasum -a 256 "$tmp/download.zip" | cut -d' ' -f1)"
    if [[ "$actual" != "$sha" ]]; then
        echo "Checksum mismatch for $url: expected $sha, got $actual" >&2
        exit 1
    fi
    if ! unzip -l "$tmp/download.zip" "$name.xcframework/Info.plist" >/dev/null; then
        echo "$url does not contain $name.xcframework/" >&2
        exit 1
    fi
    mkdir -p "$OUT_DIR"
    mv "$tmp/download.zip" "$OUT_DIR/$name.xcframework.zip"
    echo "$name: $OUT_DIR/$name.xcframework.zip"
}

fetch "$(field appsflyerAppleRpcUrl)" "$(field appsflyerAppleRpcSha256)" AppsFlyerRPC
fetch "$(field appsflyerFrameworkStaticUrl)" "$(field appsflyerFrameworkStaticSha256)" AppsFlyerLib
