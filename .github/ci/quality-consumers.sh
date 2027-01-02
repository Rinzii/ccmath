#!/usr/bin/env bash
set -euo pipefail

mode=${1:?expected consumer mode}
workspace=${2:?expected absolute work directory}
root=$(git rev-parse --show-toplevel)
consumer="$workspace/consumer"
library="$consumer/subprojects/ccmath"
ccmath=(uv run --locked --no-dev --project "$root" ccmath)

case "$mode" in
    prepare)
        mkdir -p "$library"
        cp "$root"/.github/ci/quality-consumer/* "$consumer/"
        config=$(python3 "$root/tools/ccmath_sources.py" test abs_nonstandard_extensions_config_test.cpp)
        cp "$config" "$consumer/"
        cp -R "$root/include" "$root/LICENSE" "$library/"
        "${ccmath[@]}" generate --all --output-dir "$library"
        ;;
    headers)
        cd "$workspace"
        mkdir -p mathlib
        cp -R "$library/include/ccmath/." mathlib/
        cp "$consumer/standalone.cpp" .
        "${CXX:-c++}" -std=c++17 standalone.cpp -o standalone
        ./standalone
        ;;
    tests)
        mkdir -p "$workspace/isolated"
        cp -R "$root/tests" "$library/include" "$workspace/isolated/"
        cmake -S "$workspace/isolated/tests" -B "$workspace/tests" -G Ninja \
            -DCCMATH_FIND_GTEST_PACKAGE=ON -DCCMATH_ENABLE_DETERMINISTIC=ON
        cmake --build "$workspace/tests" --parallel 4 --target ccmath-ctest-simple
        "$workspace/tests/unit/ccmath-simple-power" --gtest_list_tests --gtest_filter='PowDeterministic.*' |
            grep -F 'DoubleRuntimeMatchesGenericKernel'
        ;;
    installed)
        cmake -S "${3:-$root}" -B "$workspace/library" -G Ninja -DCCMATH_INSTALL=ON -DCCMATH_DESIRED_CXX_STANDARD=cxx_std_20
        cmake --install "$workspace/library" --prefix "$workspace/prefix"
        cmake -S "$consumer" -B "$workspace/installed" -G Ninja -DCCMATH_PACKAGE_PREFIX="$workspace/prefix"
        cmake --build "$workspace/installed"
        "$workspace/installed/consumer"
        ;;
    modules)
        cmake -S "$consumer" -B "$workspace/modules" -G Ninja -DCCMATH_TEST_MODULE=ON
        cmake -S "$consumer" -B "$workspace/modules-runtime" -G Ninja -DCCMATH_TEST_MODULE=ON \
            -DCCMATH_ENABLE_RUNTIME_CPU_DETECTION=ON

        cmake -S "$library" -B "$workspace/module-package" -G Ninja -DCCMATH_INSTALL=ON \
            -DCCMATH_ENABLE_DETERMINISTIC=ON -DCCMATH_ENABLE_NONSTANDARD_EXTENSIONS=ON
        cmake --install "$workspace/module-package" --prefix "$workspace/module-prefix"
        cmake -S "$consumer" -B "$workspace/modules-installed" -G Ninja -DCCMATH_TEST_MODULE=ON \
            -DCCMATH_PACKAGE_PREFIX="$workspace/module-prefix" -DCCMATH_TEST_MODULE_OPTIONS=ON

        for build in "$workspace/modules" "$workspace/modules-runtime" "$workspace/modules-installed"; do
            cmake --build "$build"
            ctest --test-dir "$build" --output-on-failure --no-tests=error
        done
        ;;
    cmake)
        cmake -S "$consumer" -B "$workspace/cmake" -G Ninja
        cmake --build "$workspace/cmake" --target consumer
        "$workspace/cmake/consumer"
        ;;
    freestanding)
        cmake -S "$consumer" -B "$workspace/freestanding" -G Ninja -DCCMATH_FREESTANDING=ON
        cmake --build "$workspace/freestanding" --target freestanding-consumer
        ;;
    extensions)
        cmake -S "$consumer" -B "$workspace/extensions" -G Ninja -DCCMATH_ENABLE_NONSTANDARD_EXTENSIONS=ON
        cmake --build "$workspace/extensions" --target extension-consumer
        "$workspace/extensions/extension-consumer"
        ;;
    bazel|msbuild)
        "${ccmath[@]}" verify "--$mode-consumer" "$consumer"
        ;;
    meson)
        CXXFLAGS="${CXXFLAGS:-} -DCCMATH_EXPECT_DEFAULT" meson setup --wrap-mode=forcefallback "$workspace/meson" "$consumer"
        meson compile -C "$workspace/meson"
        "$workspace/meson/consumer"
        ;;
    premake)
        cd "$consumer"
        premake5 gmake
        CXXFLAGS="${CXXFLAGS:-} -DCCMATH_EXPECT_DEFAULT" make config=release
        ./bin/consumer
        ;;
    *)
        echo "Unknown consumer mode: $mode" >&2
        exit 2
        ;;
esac
