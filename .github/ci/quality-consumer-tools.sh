#!/usr/bin/env bash
set -euo pipefail

bash .github/ci/install-apt.sh libgtest-dev meson ninja-build

tools="$RUNNER_TEMP/ccmath-tools"
mkdir -p "$tools"

archive="$RUNNER_TEMP/premake.tar.gz"
bash .github/ci/download.sh premake "$archive"
tar -xf "$archive" -C "$tools" premake5

bash .github/ci/download.sh bazel "$tools/bazel"
chmod +x "$tools/premake5" "$tools/bazel"
echo "$tools" >> "$GITHUB_PATH"
