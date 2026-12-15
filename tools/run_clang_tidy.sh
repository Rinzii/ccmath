#!/bin/bash
#
# Copyright (c) Ian Pike
# Copyright (c) CCMath contributors
#
# CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
# See LICENSE for more information.
#
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run clang-tidy over a compile database using the project .clang-tidy config.
# Most checks are advisory, but cast style is enforced: any C-style cast fails the run.
# Add // NOLINT(google-readability-casting) if a cast is genuinely required.

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
db="${1:-${CCM_COMPILE_DB:-${repo_root}/out/build/ninja/ninja-clang-debug/compile_commands.json}}"
CLANG_TIDY="${CLANG_TIDY:-clang-tidy}"
header_filter="${repo_root}/(include|tests|fuzzing|benchmarks|tools)/"
# The public front-facing API under ext/ and math/ is exempt from clang-tidy.
exclude_public="${repo_root}/include/ccmath/(ext|math)/"

if [[ ! -f "${db}" ]]; then
    echo "No compile database at '${db}'. Configure the ninja-clang-debug preset or pass compile_commands.json." >&2
    exit 1
fi

db_dir="$(cd "$(dirname "${db}")" && pwd)"

project_sources() {
    python3 - "${db}" "${repo_root}" <<'PY'
import json
import sys
from pathlib import Path


def valid_entry(entry):
    if not isinstance(entry, dict):
        return False

    for key in ("directory", "file"):
        if not isinstance(entry.get(key), str) or not entry[key]:
            return False

    if "arguments" in entry:
        args = entry["arguments"]
        return isinstance(args, list) and bool(args) and all(isinstance(arg, str) for arg in args)

    return isinstance(entry.get("command"), str) and bool(entry["command"].strip())


database = Path(sys.argv[1]).resolve()
build = database.parent
root = Path(sys.argv[2])
try:
    commands = json.loads(database.read_text(encoding="utf-8"))
except (OSError, ValueError) as error:
    sys.exit(f"Cannot read {database}: {error}")

if not isinstance(commands, list) or not all(map(valid_entry, commands)):
    sys.exit(f"Invalid compilation database: {database}")

# The compile database lives in the build tree, which also holds _deps and generated code.
seen = set()
for entry in commands:
    source = (Path(entry["directory"]) / entry["file"]).resolve()
    if root not in source.parents or source in seen:
        continue

    if root in build.parents and build in source.parents:
        continue

    if {"_deps", "thirdparty"}.intersection(source.relative_to(root).parts):
        continue

    seen.add(source)
    sys.stdout.write(str(source) + "\0")

if not seen:
    sys.exit(f"No project sources in {database}")
PY
}

project_sources | (
    status=0
    while IFS= read -r -d '' tu; do
        "${CLANG_TIDY}" -p "${db_dir}" "${tu}" --quiet --header-filter="${header_filter}" \
            --exclude-header-filter="${exclude_public}" --warnings-as-errors=google-readability-casting || status=1
    done
    exit "${status}"
)

echo "clang-tidy run complete. No C-style casts."
