#!/usr/bin/env bash
set -euo pipefail

mode=${1:?expected consumer mode}
workspace=${2:?expected absolute work directory}
root=$(git rev-parse --show-toplevel)
consumer="$workspace/consumer"
vendor="$consumer/subprojects/ccmath"

case "$mode" in
    prepare)
        mkdir -p "$vendor" "$workspace/expected/cmake/in"
        cp "$root"/.github/ci/quality-consumer/* "$consumer/"
        cp "$root/integration/vendored-consumer/main.cpp" "$consumer/"
        cp "$root/tests/src/math/basic/abs_nonstandard_extensions_config_test.cpp" "$consumer/"
        cp -R "$root/include" "$root/cmake" "$vendor/"
        cp "$root"/{CMakeLists.txt,meson.build,meson_options.txt,premake5.lua} "$vendor/"

        cmake -S "$root" -B "$workspace/library" -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DCCMATH_INSTALL=ON -DCCMATH_BUILD_TESTS=OFF -DCCMATH_BUILD_EXAMPLES=OFF
        ;;
    drift)
        cp "$root/cmake/in/version.hpp.in" "$workspace/expected/cmake/in/"
        python3 "$root/tools/gen_secondary_builds.py" --manifest "$workspace/library/ccmath-build-manifest.json" \
            --source-dir "$workspace/expected" --output-dir "$workspace/generated" --update-root

        status=0
        for file in meson.build meson_options.txt premake5.lua cmake/gen/meson.build cmake/gen/ccmath/meson.build; do
            diff -u "$root/$file" "$workspace/expected/$file" || status=1
        done

        exit "$status"
        ;;
    installed)
        cmake --install "$workspace/library" --prefix "$workspace/prefix"
        cmake -S "$consumer" -B "$workspace/installed" -G Ninja -DCCMATH_PACKAGE_PREFIX="$workspace/prefix"
        cmake --build "$workspace/installed"
        "$workspace/installed/consumer"
        ;;
    vendored)
        cmake -S "$consumer" -B "$workspace/vendored" -G Ninja
        cmake --build "$workspace/vendored" --target consumer
        "$workspace/vendored/consumer"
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
    meson)
        meson setup --wrap-mode=forcefallback "$workspace/meson" "$consumer"
        meson compile -C "$workspace/meson"
        "$workspace/meson/consumer"
        ;;
    premake)
        cd "$consumer"
        premake5 gmake
        make config=release
        ./bin/consumer
        ;;
    *)
        echo "Unknown consumer mode: $mode" >&2
        exit 2
        ;;
esac
