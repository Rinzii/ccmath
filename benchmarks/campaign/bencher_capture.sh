#!/usr/bin/env bash
set -euo pipefail

kind=$1 testbed=$2 adapter=$3 repetitions=$4
shift 4

dir=$(cd "$(dirname "$0")" && pwd)
log=$(mktemp "$BENCHER_EVIDENCE/batch.XXXXXXXX")
compiler=()
if [[ $kind != compile ]]; then
  compiler=(--compiler "$BENCHER_COMPILER")
fi

bash "$dir/bencher_submit.sh" --branch "$GITHUB_REF_NAME" --hash "$GITHUB_SHA" \
  --testbed "$testbed" --spec intel-v1 --adapter "$adapter" "$@" 2>&1 | tee "$log"

python3 "$dir/bencher_evidence.py" "$log" "$BENCHER_EVIDENCE" \
  --project "$BENCHER_PROJECT" --branch "$GITHUB_REF_NAME" --commit "$GITHUB_SHA" \
  --kind "$kind" --testbed "$testbed" --adapter "$adapter" --repetitions "$repetitions" "${compiler[@]}"
