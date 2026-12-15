#!/usr/bin/env bash
set -euo pipefail

stage=$(mktemp -d "$RUNNER_TEMP/ccmath-xcode12.XXXXXX")
release_url=https://swcdn.apple.com/content/downloads/46/21/001-89745-A_56FM390IW5/v1um2qppgfdnam2e9cdqcqu2r6k8aa3lis

extract_package() {
    local package=$1 digest=$2
    curl --proto '=https' --proto-redir '=https' --fail --location --silent --show-error --retry 2 \
        --output "$stage/$package.pkg" "$release_url/$package.pkg"
    echo "$digest  $stage/$package.pkg" | shasum -a 256 --check
    pkgutil --expand-full "$stage/$package.pkg" "$stage/$package"
}

extract_package CLTools_Executables 80de9cffd83943911dad7847487d2896e5f2f45d6f7344191734207a3a0e6b5b
extract_package CLTools_macOSLMOS_SDK edb4c8c65491dfb49acff7dbd80ac6cbddccb4908567cd5ce9f9513e549be7fa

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
