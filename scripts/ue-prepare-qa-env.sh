#!/usr/bin/env bash
# Writes the Demo's QA credentials file, UE_5.1_Demo/Demo/Content/AfQa/af-qa.env, which switches
# the Demo to the QA auto-run (Source/Demo/AfQa). The file is gitignored and staged as a loose file
# (DefaultGame.ini DirectoriesToAlwaysStageAsNonUFS).
#
# Source, in order: the ENV_FILE environment variable (CI secret, the whole file's text), then the
# repo .env (local runs; start from .af-e2e/env.example). Needs DEV_KEY; iOS also needs APP_ID.
#
# Usage: scripts/ue-prepare-qa-env.sh          write af-qa.env
#        scripts/ue-prepare-qa-env.sh --clean  remove it (normal, non-QA Demo builds)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
QA_DIR="$ROOT/UE_5.1_Demo/Demo/Content/AfQa"
QA_ENV="$QA_DIR/af-qa.env"

if [[ "${1:-}" == "--clean" ]]; then
    rm -f "$QA_ENV"
    rmdir "$QA_DIR" 2>/dev/null || true
    echo "removed $QA_ENV"
    exit 0
fi

if [[ -n "${ENV_FILE:-}" ]]; then
    TEXT="$ENV_FILE"
elif [[ -f "$ROOT/.env" ]]; then
    TEXT="$(cat "$ROOT/.env")"
else
    echo "error: no ENV_FILE and no $ROOT/.env (copy .af-e2e/env.example to .env and fill it in)" >&2
    exit 1
fi

value() { printf '%s\n' "$TEXT" | sed -n "s/^[[:space:]]*$1[[:space:]]*=[[:space:]]*//p" | tail -1 | tr -d '"\r'; }
DEV_KEY="$(value DEV_KEY)"
APP_ID="$(value APP_ID)"
[[ -n "$DEV_KEY" ]] || { echo "error: DEV_KEY is empty" >&2; exit 1; }
[[ -n "$APP_ID" ]] || echo "warning: APP_ID is empty; the iOS QA run will stop at [AF_QA][CONFIG]" >&2

mkdir -p "$QA_DIR"
umask 077
printf 'DEV_KEY=%s\nAPP_ID=%s\n' "$DEV_KEY" "$APP_ID" > "$QA_ENV"
echo "wrote $QA_ENV (DEV_KEY ${#DEV_KEY} chars, APP_ID ${APP_ID:-<empty>})"
