#!/usr/bin/env bash
# Posts one plain-text message to Slack through an incoming webhook.
#   SLACK_WEBHOOK_URL=... scripts/ci-slack-notify.sh "text"
# Does nothing when SLACK_WEBHOOK_URL is empty, and never fails the job: a Slack outage must not
# change a release result. The webhook URL is a secret: it is read from the environment only and
# never printed.
set -uo pipefail

text="${1:-}"
if [[ -z "${SLACK_WEBHOOK_URL:-}" ]]; then
  echo "Slack: no webhook configured, skipped"
  exit 0
fi
if [[ -z "$text" ]]; then
  echo "Slack: empty message, skipped"
  exit 0
fi

payload="$(jq -n --arg t "$text" '{text: $t}')" || { echo "Slack: could not build the payload"; exit 0; }
# The URL goes through a config on stdin, so it does not show up in the process list.
if printf 'url = "%s"\n' "$SLACK_WEBHOOK_URL" | curl -fsS -o /dev/null --max-time 20 \
     -H 'Content-Type: application/json' --data-binary "$payload" --config - ; then
  echo "Slack: sent"
else
  echo "Slack: send failed (ignored)"
fi
exit 0
