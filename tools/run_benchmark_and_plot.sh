#!/usr/bin/env bash
set -euo pipefail

tools_dir="$(cd "$(dirname "$0")" && pwd)"
exec "${PYTHON:-python3}" "$tools_dir/../benchmarks/campaign/study.py" "$@"
