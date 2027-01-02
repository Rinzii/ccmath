#!/usr/bin/env bash
# Build a minimal CORE-MATH pow/powf oracle prefix for rigorous validation.
#
# Usage: tools/coremath/build_prefix.sh <install-prefix>
#
# The prefix layout matches cmake/config/FindCoreMath.cmake discovery:
#   <prefix>/include/crmath.h
#   <prefix>/lib/libcoremath_oracle.a

set -euo pipefail

prefix="${1:?usage: build_prefix.sh <install-prefix>}"
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
work_dir="${CCMATH_COREMATH_BUILD_DIR:-${TMPDIR:-/tmp}/ccmath-coremath-build-$$}"
build_dir="${work_dir}/build"

cleanup() {
    if [[ "${CCMATH_COREMATH_KEEP_BUILD:-}" != "1" ]]; then
        rm -rf "${work_dir}"
    fi
}
trap cleanup EXIT

cmake -S "${repo_root}/tests/cmake/coremath" -B "${build_dir}" \
    -DCMAKE_INSTALL_PREFIX="${prefix}" \
    -DCMAKE_BUILD_TYPE=Release

cmake --build "${build_dir}" --config Release --parallel
cmake --install "${build_dir}" --config Release

echo "CORE-MATH oracle prefix installed to ${prefix}"
