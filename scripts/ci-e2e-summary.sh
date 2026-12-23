#!/usr/bin/env bash
# Prints a Markdown summary of an af-scenario-runner report: totals, then each phase and check with
# its status. Leaves out the device ID, log evidence and file paths, which can hold device
# identifiers (GAID, AppsFlyer UID, serial number): the summary is safe for a public CI log.
#
# Usage: scripts/ci-e2e-summary.sh <report.json>
# Exits 0 when overall_status is PASS, 1 otherwise.
set -euo pipefail

REPORT="${1:?usage: $0 <report.json>}"
[[ -f "$REPORT" ]] || { echo "error: no report at $REPORT" >&2; exit 1; }

jq -r '
  "### E2E \(.platform): \(.overall_status)",
  "",
  "\(.passed)/\(.total_checks) passed, \(.failed) failed, \(.warned // 0) warned",
  "",
  "| Phase | Check | Status |",
  "| --- | --- | --- |",
  (.phases[] | .phase_id as $p
    | if ((.checks // {}) | length) == 0 then "| \($p) | (no checks recorded) | \(.status) |"
      else (.checks | to_entries[] | "| \($p) | \(.key) | \(.value.status) |") end)
' "$REPORT"

[[ "$(jq -r '.overall_status' "$REPORT")" == "PASS" ]]
