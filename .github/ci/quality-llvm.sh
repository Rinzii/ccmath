#!/usr/bin/env bash
set -euo pipefail

tool=${1:?expected clang-format or clang-tidy}
install=${2:?expected tool directory}
case "$tool" in
    clang-format) version=$(< tools/clang_format_version) ;;
    clang-tidy) version=$(< tools/clang_tidy_version) ;;
    *) exit 2 ;;
esac

if [[ ! -x "$install/bin/$tool" ]]; then
    staging=$(mktemp -d)
    release="LLVM-${version}-Linux-X64"
    archive="$staging/$release.tar.xz"
    bash .github/ci/download.sh llvm "$archive" "$version"
    tar -xf "$archive" -C "$staging"

    mkdir -p "$install/bin" "$install/lib"
    cp -L "$staging/$release/bin/$tool" "$install/bin/"
    while read -r soname arrow path _; do
        if [[ "$arrow" == '=>' && "$path" == "$staging/"* ]]; then
            cp -L "$path" "$install/lib/$soname"
        fi
    done < <(ldd "$staging/$release/bin/$tool")

    if [[ "$tool" == clang-tidy ]]; then
        major=${version%%.*}
        mkdir -p "$install/lib/clang/$major"
        cp -R "$staging/$release/lib/clang/$major/include" "$install/lib/clang/$major/"
    fi
fi

"$install/bin/$tool" --version | grep -F "$version"
