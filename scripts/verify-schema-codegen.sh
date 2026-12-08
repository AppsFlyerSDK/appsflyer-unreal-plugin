#!/usr/bin/env bash
# Checks the committed Unreal outputs against schema/appsflyer-plugins-rpc-schema.json.
#
# 1. The schema version pin (schema/rpc-schema.version) matches the schema JSON.
# 2. An independent Python read of the schema agrees with the generated sources:
#    one Blueprint node per Unreal-visible method, every method in the method table with
#    its wire names, and every enum key present in each wire value map.
# 3. The generated files are byte-identical to a fresh generator run (af-schema-compiler --check).
#
# Prints "Schema/codegen parity OK (<n> methods)" and exits 0, or names each problem and exits 1.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SCHEMA="${ROOT}/schema/appsflyer-plugins-rpc-schema.json"
PIN="${ROOT}/schema/rpc-schema.version"
SRC="${ROOT}/AppsFlyerSDK/Source/AppsFlyerSDK"
LIBRARY_H="${SRC}/Public/Generated/AppsFlyerSDKLibrary.h"
METHODS_CPP="${SRC}/Private/Generated/AppsFlyerRpcMethods.cpp"

for f in "${SCHEMA}" "${PIN}" "${LIBRARY_H}" "${METHODS_CPP}"; do
  if [[ ! -f "${f}" ]]; then
    echo "Missing ${f#"${ROOT}/"} (run scripts/codegen/run.sh)" >&2
    exit 1
  fi
done

COUNT="$(python3 -I - "${SCHEMA}" "${PIN}" "${LIBRARY_H}" "${METHODS_CPP}" <<'PY'
import json
import re
import sys

schema_path, pin_path, library_path, methods_path = sys.argv[1:5]
schema = json.load(open(schema_path, encoding="utf-8"))
pin = open(pin_path, encoding="utf-8").read().strip()
library = open(library_path, encoding="utf-8").read()
table = open(methods_path, encoding="utf-8").read()
problems = []

if pin != schema.get("schemaVersion"):
    problems.append(f'version pin: schema/rpc-schema.version is "{pin}" but the schema JSON is "{schema.get("schemaVersion")}"')


def visibility(method):
    plugins = method.get("plugins") or {}
    value = plugins.get("unreal", plugins.get("default", "public"))
    return value if value in ("public", "internal", "none") else "public"


methods = {m["name"]: m for m in schema.get("methods", [])}
public = sorted(n for n, m in methods.items() if visibility(m) == "public")
in_table = sorted(n for n, m in methods.items() if visibility(m) != "none")

# Blueprint nodes: DisplayName is the schema method name.
nodes = re.findall(r'UFUNCTION\([^\n]*DisplayName = "([^"]+)"', library)
for name in sorted(set(public) - set(nodes)):
    problems.append(f"missing Blueprint node for {name}")
for name in sorted(set(nodes) - set(public)):
    problems.append(f"Blueprint node {name} is not an Unreal-visible schema method")

# Method table rows: {"name", isPublic, {androidWire|nullptr, ...}, {iosWire|nullptr, ...}, ...
row_re = re.compile(r'^\s*\{"(\w+)", (true|false), \{(nullptr|"[^"]*"), [^}]*\}, \{(nullptr|"[^"]*"), [^}]*\}', re.M)
rows = {m.group(1): m for m in row_re.finditer(table)}
for name in sorted(set(in_table) - set(rows)):
    problems.append(f"method table is missing {name}")
for name in sorted(set(rows) - set(in_table)):
    problems.append(f"method table has {name}, which is not in the schema for unreal")
for name in sorted(set(rows) & set(in_table)):
    row = rows[name]
    if (row.group(2) == "true") != (name in public):
        problems.append(f"method table visibility of {name} is wrong")
    rpc = methods[name].get("rpc") or {}
    for platform, group in (("android", 3), ("ios", 4)):
        spec = rpc.get(platform)
        expected = f'"{spec["method"]}"' if spec else "nullptr"
        if row.group(group) != expected:
            problems.append(f"{name}: {platform} wire method is {row.group(group)}, schema says {expected}")

# Wire value maps.
arrays = {}
for m in re.finditer(r"const (?:MappingEntry|ValueMapEntry) (\w+)\[\] = \{(.*?)\n\};", table, re.S):
    arrays[m.group(1)] = m.group(2)


def merged_properties(node):
    props = dict(node.get("properties") or {})
    for variant in node.get("oneOf") or node.get("anyOf") or []:
        props.update(merged_properties(variant))
    return props


def enum_values(method, source, path):
    node = merged_properties((method.get("publicApi") or {}).get("parameters") or {}).get(source) or {}
    for step in [s for s in (path or "").split("/") if s]:
        node = merged_properties(node).get(step) or {}
    return node.get("enum")


for name in sorted(set(rows) & set(in_table)):
    method = methods[name]
    for platform in ("android", "ios"):
        mappings = (method.get("mappings") or {}).get(platform) or {}
        entries = arrays.get(f"kAf_{name}_{platform}", "")
        for target, rule in mappings.items():
            if "valueMap" not in rule and "transform" not in rule:
                continue
            keys = enum_values(method, rule["from"], rule.get("path"))
            if not keys:
                continue
            ref = re.search(r'\{"' + re.escape(target) + r'", "[^"]*", [^,]+, (\w+), \d+\}', entries)
            if not ref or ref.group(1) not in arrays:
                problems.append(f"{name} {platform} {target}: no wire value map")
                continue
            present = set(re.findall(r'\{"([^"]*)", "[^"]*"\}', arrays[ref.group(1)]))
            for key in keys:
                if key not in present:
                    problems.append(f"{name} {platform} {target}: wire value map has no key {key}")
            if "valueMap" in rule:
                for key, value in rule["valueMap"].items():
                    if f'{{"{key}", "{value}"}}' not in arrays[ref.group(1)]:
                        problems.append(f"{name} {platform} {target}: {key} should map to {value}")

if problems:
    for p in problems:
        print(p, file=sys.stderr)
    sys.exit(1)
print(len(public))
PY
)"

if ! "${ROOT}/scripts/codegen/run.sh" --check >/dev/null; then
  echo "Generated files are stale: a fresh generator run differs (run scripts/codegen/run.sh)" >&2
  "${ROOT}/scripts/codegen/run.sh" --check >&2 || true
  exit 1
fi

echo "Schema/codegen parity OK (${COUNT} methods)"
