#!/usr/bin/env bash
# Prints the af-android-plugin-bridge version that the AppsFlyer Android BOM manages.
# Usage: ./scripts/resolve-android-rpc-from-bom.sh <bom_version>
set -euo pipefail

BOM="${1:?bom version}"
[[ "$BOM" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "::error::bad BOM version: $BOM" >&2; exit 1; }
REPO="${AF_ANDROID_MAVEN_REPO:-https://art.af-sdk.io/android/maven}"
POM_URL="${REPO%/}/com/appsflyer/af-android-sdk-bom/${BOM}/af-android-sdk-bom-${BOM}.pom"

if ! bridge="$(curl -fsSL "$POM_URL" | python3 -I -c '
import sys
import xml.etree.ElementTree as ET

NS = {"m": "http://maven.apache.org/POM/4.0.0"}
root = ET.parse(sys.stdin).getroot()
for dep in root.findall(".//m:dependencyManagement/m:dependencies/m:dependency", NS):
    aid = dep.find("m:artifactId", NS)
    if aid is not None and (aid.text or "").strip() == "af-android-plugin-bridge":
        ver = dep.find("m:version", NS)
        if ver is not None and (ver.text or "").strip():
            print(ver.text.strip())
            sys.exit(0)
sys.exit("af-android-plugin-bridge not found in the BOM")
')"; then
  echo "::error::cannot read af-android-plugin-bridge from BOM ${BOM} (${POM_URL})" >&2
  exit 1
fi
printf '%s\n' "$bridge"
