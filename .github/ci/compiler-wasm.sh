#!/usr/bin/env bash
set -euo pipefail

workspace=${1:?expected a build directory}
mkdir -p "$workspace"

config=$(python3 tools/ccmath_sources.py test config_test.cpp)
sources=(-std=c++17 -O2 -Iinclude "$config" .github/ci/compiler-runtime.cpp)
inputs="3 4 134217729 134217727 -18014398509481984"
node="${EMSDK_NODE:-node}"

for bits in 32 64; do
    em++ "-m$bits" "${sources[@]}" -sENVIRONMENT=node -o "$workspace/wasm$bits.js"
    "$node" "$workspace/wasm$bits.js" <<< "$inputs"
done

uvx --from ziglang==0.17.1 python-zig c++ -target wasm32-wasi "${sources[@]}" -o "$workspace/wasi.wasm"
"$node" --input-type=module -e '
    import { readFileSync } from "node:fs";
    import { WASI } from "node:wasi";
    const wasi = new WASI({ version: "preview1" });
    const module = await WebAssembly.instantiate(readFileSync(process.argv[1]), wasi.getImportObject());
    process.exitCode = wasi.start(module.instance);
' "$workspace/wasi.wasm" <<< "$inputs"
