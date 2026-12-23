#!/usr/bin/env bash
# Downloads the dynamic iOS xcframeworks named in version/ios-versions.json, checks the SHA-256 of
# each vendor zip and stores it in AppsFlyerSDK/Source/ThirdParty/iOS/ as <Name>.xcframework.zip
# with <Name>.xcframework/ at the zip root: UnrealBuildTool unpacks a zip with that name and picks
# the slice itself. Vendor zips that nest the xcframework in a folder are repacked.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSIONS="$REPO_ROOT/version/ios-versions.json"
OUT_DIR="$REPO_ROOT/AppsFlyerSDK/Source/ThirdParty/iOS"

field() {
    /usr/bin/python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))[sys.argv[2]])' "$VERSIONS" "$1"
}

# fetch <url> <sha256> <framework name>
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

    unzip -q "$tmp/download.zip" -d "$tmp/unpacked"
    local found
    found="$(find "$tmp/unpacked" -maxdepth 2 -type d -name "$name.xcframework" -not -path '*/__MACOSX/*' | head -n 1)"
    if [[ -z "$found" || ! -f "$found/Info.plist" ]]; then
        echo "$url does not contain $name.xcframework/" >&2
        exit 1
    fi
    local slice="$found/ios-arm64/$name.framework/$name"
    if ! file "$slice" | grep -q 'dynamically linked shared library'; then
        echo "$url: $slice is not a dynamic library" >&2
        exit 1
    fi
    if [[ ! -f "$found/ios-arm64/$name.framework/PrivacyInfo.xcprivacy" ]]; then
        echo "$url: $name has no PrivacyInfo.xcprivacy in the ios-arm64 slice" >&2
        exit 1
    fi

    mkdir -p "$OUT_DIR"
    rm -f "$OUT_DIR/$name.xcframework.zip"
    # -y keeps the symlinks of the macOS-style (Versions/) slices.
    (cd "$(dirname "$found")" && zip -qry -X "$OUT_DIR/$name.xcframework.zip" "$name.xcframework")
    echo "$name: $OUT_DIR/$name.xcframework.zip"
}

fetch "$(field appsflyerAppleRpcUrl)" "$(field appsflyerAppleRpcSha256)" AppsFlyerRPC
fetch "$(field appsflyerFrameworkUrl)" "$(field appsflyerFrameworkSha256)" AppsFlyerLib
