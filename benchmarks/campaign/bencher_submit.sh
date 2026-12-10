#!/usr/bin/env bash
set -euo pipefail

submission=$(bencher run --project "$BENCHER_PROJECT" --detach --format json --quiet "$@")
job=$(jq -er '.job | strings | select(length == 36)' <<< "$submission")
printf 'Submitted Bencher job %s\n' "$job"

bencher run --project "$BENCHER_PROJECT" --job "$job" --job-timeout 3600 --job-poll-interval 15
