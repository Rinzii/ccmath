#!/usr/bin/env bash
set -euo pipefail

sudo apt-get update -qq
sudo apt-get install -yqq --no-install-recommends libgtest-dev meson ninja-build

tools="$RUNNER_TEMP/ccmath-tools"
mkdir -p "$tools"

archive="$RUNNER_TEMP/premake.tar.gz"
curl --fail --location --retry 3 --output "$archive" https://github.com/premake/premake-core/releases/download/v5.0.0-beta8/premake-5.0.0-beta8-linux.tar.gz
echo "63edd3e7461eebdd45b500a3c7e8ad4e7a67d68f230010f9a97cbb71b4ec59c8  $archive" | sha256sum --check
tar -xf "$archive" -C "$tools" premake5

curl --fail --location --retry 3 --output "$tools/bazel" https://github.com/bazelbuild/bazel/releases/download/8.4.0/bazel-8.4.0-linux-x86_64
echo "43445203739a7fd4eb28abbbee8803f24998e6259cc618a3323fb32bd7fa4f30  $tools/bazel" | sha256sum --check
chmod +x "$tools/premake5" "$tools/bazel"
echo "$tools" >> "$GITHUB_PATH"
