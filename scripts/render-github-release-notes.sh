#!/usr/bin/env bash
# Prints the GitHub release body for a plugin version: its RELEASENOTES.md section (for an RC,
# the X.Y.Z-rcN section, else the X.Y.Z one), or, when there is none, the SDK versions from
# version/plugin-version.json.
# Usage: ./scripts/render-github-release-notes.sh <X.Y.Z or X.Y.Z-rcN>
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="${1:?plugin version}"
[[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-rc[0-9]+)?$ ]] || { echo "::error::bad version: $VERSION" >&2; exit 1; }
PV="$ROOT/version/plugin-version.json"

if python3 -I - "$VERSION" "${VERSION%%-rc*}" "$ROOT/RELEASENOTES.md" <<'PY'
import re, sys
version, base, path = sys.argv[1:4]
lines = open(path, encoding="utf-8").read().replace("\r\n", "\n").split("\n")
heading = re.compile(r"^(#+)[ \t]+(\S+)[ \t]*$")
for wanted in (version, base):
    for i, line in enumerate(lines):
        m = heading.match(line)
        if m and m.group(2) == wanted:
            body = []
            for nxt in lines[i + 1:]:
                n = heading.match(nxt)
                if n and len(n.group(1)) <= len(m.group(1)):
                    break
                body.append(nxt)
            text = "\n".join(body).strip()
            if text:
                print(text)
                sys.exit(0)
sys.exit(2)
PY
then
  exit 0
fi

cat <<NOTES
- Android SDK: $(jq -r '.androidSdkBomVersion' "$PV") (BOM), plugin bridge $(jq -r '.androidRpcVersion' "$PV").
- iOS SDK: AppsFlyerLib $(jq -r '.iosFrameworkVersion' "$PV"), AppsFlyerRPC $(jq -r '.iosRpcVersion' "$PV").
NOTES
