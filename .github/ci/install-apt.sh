#!/usr/bin/env bash
set -euo pipefail

apt=(sudo apt-get -o Acquire::Retries=4 -o Acquire::http::Timeout=30 -o DPkg::Lock::Timeout=60)
"${apt[@]}" update -qq
"${apt[@]}" install -y --no-install-recommends "$@"
