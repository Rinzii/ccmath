#!/usr/bin/env bash
set -euo pipefail

stage=$(mktemp -d "$RUNNER_TEMP/ccmath-xcode12.XXXXXX")

extract_package() {
    local package=$1
    bash .github/ci/download.sh "$package" "$stage/$package.pkg"
    pkgutil --expand-full "$stage/$package.pkg" "$stage/$package"
}

extract_package CLTools_Executables
extract_package CLTools_macOSLMOS_SDK

tools=Payload/Library/Developer/CommandLineTools
cxx="$stage/CLTools_Executables/$tools/usr/bin/clang++"
codesign --verify -R='anchor apple' "$cxx"
"$cxx" --version | grep -F '(clang-1200.0.32.29)'

sdk="$stage/CLTools_macOSLMOS_SDK/$tools/SDKs/MacOSX10.15.sdk"
export COMPILER_FLAGS="-target x86_64-apple-macos10.15 -isysroot \"$sdk\""
python3 .github/ci/compiler-check.py apple 12.0.0 "$cxx" --run-consumer

cmake -S . -B "$stage/build" -G Ninja -DCMAKE_CXX_COMPILER="$cxx" -DCMAKE_OSX_SYSROOT="$sdk" \
    -DCMAKE_OSX_ARCHITECTURES=x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15 -DCCMATH_BUILD_EXAMPLES=ON
cmake --build "$stage/build" --parallel 4
