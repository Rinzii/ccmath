#!/usr/bin/env bash
set -euo pipefail

if [[ -n "${CCMATH_TIDY_STATUS:-}" ]]; then
    touch "$CCMATH_TIDY_STATUS/started"
    if ! "${CCMATH_TIDY_BINARY:-clang-tidy}" --warnings-as-errors=google-readability-casting "$@"; then
        touch "$CCMATH_TIDY_STATUS/failed"
        exit 1
    fi
    exit 0
fi

database=${1:?expected compilation database}
jq -e 'type == "array" and length > 0 and all(.[]; (.file | type == "string") and (.directory | type == "string"))' "$database" >/dev/null

export CCMATH_TIDY_STATUS
CCMATH_TIDY_STATUS=$(mktemp -d)
export CLANG_TIDY="$PWD/.github/ci/quality-tidy.sh"
bash tools/run_clang_tidy.sh "$database"

if [[ ! -e "$CCMATH_TIDY_STATUS/started" || -e "$CCMATH_TIDY_STATUS/failed" ]]; then
    echo "clang-tidy failed or did not analyze any project translation units" >&2
    exit 1
fi
