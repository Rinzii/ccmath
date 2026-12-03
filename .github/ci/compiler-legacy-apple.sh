#!/usr/bin/env bash
set -euo pipefail

if [[ -z "$ARCHIVE_URL" || ${#ARCHIVE_SHA256} != 64 || "$ARCHIVE_SHA256" == *[!0-9a-f]* ]]; then
    echo "::error::Xcode 12.0 is unprovisioned. In environment legacy-xcode12, set secret CCMATH_XCODE12_ARCHIVE_URL and variable CCMATH_XCODE12_ARCHIVE_SHA256 for a private tar archive containing XcodeDefault.xctoolchain/ and MacOSX.sdk/."
    exit 1
fi
test "$(uname -m)" = x86_64
archive="$RUNNER_TEMP/xcode12.tar"
curl --proto '=https' --proto-redir '=https' --fail --location --silent --show-error --output "$archive" "$ARCHIVE_URL"
echo "$ARCHIVE_SHA256  $archive" | shasum -a 256 --check
tar -xf "$archive" -C "$RUNNER_TEMP"
cxx="$RUNNER_TEMP/XcodeDefault.xctoolchain/usr/bin/clang++"
codesign --verify -R='anchor apple' "$cxx"
"$cxx" --version | grep -F 'clang-1200.0.32.2'
test -d "$RUNNER_TEMP/MacOSX.sdk/usr/include"
export COMPILER_FLAGS="-isysroot $RUNNER_TEMP/MacOSX.sdk"
python3 .github/ci/compiler-check.py apple 12.0.0 "$cxx"
