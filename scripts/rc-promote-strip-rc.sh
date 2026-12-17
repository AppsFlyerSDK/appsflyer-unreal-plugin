#!/usr/bin/env bash
# Promotes an RC to the release version after rc-smoke/github is green: strips -rcN from every
# version pin and renames the "### X.Y.Z-rcN" release-notes heading to "### X.Y.Z".
# Usage: ./scripts/rc-promote-strip-rc.sh <X.Y.Z>
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

PROMOTED="${1:?release version X.Y.Z}"
[[ "$PROMOTED" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "::error::bad release version: $PROMOTED"; exit 1; }

PV_JSON=version/plugin-version.json
CURRENT="$(jq -r '.pluginVersion' "$PV_JSON")"
if [[ "$CURRENT" == "$PROMOTED" ]]; then
  echo "Already at $PROMOTED"
  exit 0
fi
if [[ ! "$CURRENT" =~ ^${PROMOTED//./\\.}-rc[0-9]+$ ]]; then
  echo "::error::cannot promote $CURRENT to $PROMOTED"
  exit 1
fi

python3 -I - "$CURRENT" "$PROMOTED" RELEASENOTES.md <<'PY'
import re, sys
current, promoted, path = sys.argv[1:4]
raw = open(path, "rb").read().decode("utf-8")
has = lambda v: re.search(r"^#+[ \t]+" + re.escape(v) + r"[ \t]*\r?$", raw, re.M)
if has(current) and not has(promoted):
    raw = re.sub(r"^(#+[ \t]+)" + re.escape(current) + r"([ \t]*\r?)$", r"\g<1>" + promoted + r"\g<2>", raw, count=1, flags=re.M)
    open(path, "wb").write(raw.encode("utf-8"))
    print(f"RELEASENOTES.md: {current} -> {promoted}")
PY

./scripts/update-plugin-versions.sh "$PROMOTED" \
  "$(jq -r '.iosRpcVersion' "$PV_JSON")" "$(jq -r '.iosFrameworkVersion' "$PV_JSON")" \
  "$(jq -r '.androidSdkBomVersion' "$PV_JSON")" "$(jq -r '.androidRpcVersion' "$PV_JSON")"

echo "Promoted $CURRENT -> $PROMOTED"
