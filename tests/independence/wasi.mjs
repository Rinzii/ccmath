// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
import { readFileSync } from "node:fs";
import { WASI } from "node:wasi";

const module = new WebAssembly.Module(readFileSync(process.argv[2]));
for (const entry of WebAssembly.Module.imports(module)) {
    // Compiler-rt's integer remainder helper may require stack protection.
    if (entry.module !== "wasi_snapshot_preview1" || entry.name !== "random_get" || entry.kind !== "function") {
        throw new Error(`Unexpected WebAssembly import ${entry.module}.${entry.name}`);
    }
}

const wasi = new WASI({ version: "preview1" });
const instance = new WebAssembly.Instance(module, wasi.getImportObject());
wasi.initialize(instance);
process.exitCode = instance.exports.main(0, 0);
