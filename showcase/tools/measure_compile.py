#!/usr/bin/env python3
# Copyright (c) Ian Pike
# Copyright (c) CCMath contributors
#
# CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
# See LICENSE for more information.
#
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Measure compile-time cost and object footprint for showcase backends."""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path
from statistics import fmean

ROOT = Path(__file__).resolve().parents[2]
SHOWCASE = ROOT / "showcase"
CONFIG = json.loads((SHOWCASE / "config" / "functions.json").read_text())
TEMPLATE = (SHOWCASE / "common" / "compile" / "probe_template.cpp.in").read_text()

CCMATH_PATHS = {
    "sqrt": [
        ("ccmath/public_default", "constexpr", '#include "ccmath/math/power/sqrt.hpp"', "ccm::sqrt({x})"),
        ("ccmath/generic_gen", "constexpr", '#include "ccmath/math/power/__sqrt/kernel.hpp"', "ccm::_internal::gen::sqrt_gen<double>({x})"),
        ("ccmath/runtime_rt", "runtime", '#include "ccmath/math/power/__sqrt/policy.hpp"', "ccm::_internal::rt::sqrt_rt<double>({x})"),
        # TODO: add the runtime_simd row back once the SSE2 and NEON layer exists.
        ("ccmath/runtime_builtin", "runtime", '#include <cmath>', "__builtin_sqrt({x})"),
    ],
    "sin": [
        ("ccmath/public_default", "constexpr", '#include "ccmath/math/trig/sin.hpp"', "ccm::sin({x})"),
        ("ccmath/generic_gen", "constexpr", '#include "ccmath/math/trig/__sin/kernel.hpp"', "ccm::_internal::gen::sin_gen({x})"),
        ("ccmath/runtime_rt", "runtime", '#include "ccmath/math/trig/__sin/policy.hpp"', "ccm::_internal::rt::sin_rt({x})"),
        ("ccmath/runtime_builtin", "runtime", '#include <cmath>', "__builtin_sin({x})"),
    ],
}

GCEM_BACKENDS = {
    "sqrt": ('gcem', 'constexpr', '#include "gcem.hpp"', "gcem::sqrt({x})"),
    "sin": ('gcem', 'constexpr', '#include "gcem.hpp"', "gcem::sin({x})"),
}
CONSTANT_BASELINE = "ccmath/public_default"
GCEM_COMPILE_LIMIT = 1.25


def cxx_compiler() -> str:
    return os.environ.get("CXX", "clang++")


def render_probe(evaluation: str, include_line: str, expr: str, inputs: list[float]) -> str:
    if evaluation == "runtime":
        call = expr.format(x="x")
        body = f"double evaluate(double x) {{ return {call}; }}"
    else:
        calls = [expr.format(x=repr(value)) for value in inputs]
        body = "\n".join(f"static_assert({call} == {call});" for call in calls)

    return TEMPLATE.replace("@@INCLUDE_BLOCK@@", include_line).replace("@@PROBE_BODY@@", body)


def object_text_bytes(obj_path: Path) -> int | None:
    size_tool = shutil.which("llvm-size") or shutil.which("size")
    if size_tool is None or not obj_path.exists():
        return None

    proc = subprocess.run([size_tool, "-A", str(obj_path)], capture_output=True, text=True, check=False)
    if proc.returncode != 0 and sys.platform == "darwin":
        proc = subprocess.run([size_tool, "-m", str(obj_path)], capture_output=True, text=True, check=False)

    if proc.returncode != 0:
        return None

    sizes: list[int] = []
    for line in proc.stdout.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue

        section = parts[0]
        if section in (".text", "__text") or section.startswith((".text.", ".text$")):
            sizes.append(int(parts[1]))
        elif line.strip().startswith("Section (__TEXT, __text):"):
            sizes.append(int(parts[-1]))

    return sum(sizes) if sizes else None


def compile_probe(src: Path, obj: Path, include_dirs: list[Path]) -> dict:
    cmd = [
        cxx_compiler(),
        "-std=c++20",
        "-O2",
        "-c",
        *[f"-I{d}" for d in include_dirs],
        "-o",
        str(obj),
        str(src),
    ]
    start = time.perf_counter()
    proc = subprocess.run(cmd, capture_output=True, text=True, check=False)
    elapsed = time.perf_counter() - start
    result = {
        "compile_seconds": elapsed,
        "compile_ok": proc.returncode == 0,
        "object_bytes": obj.stat().st_size if obj.exists() else 0,
        "text_section_bytes": object_text_bytes(obj),
        "command": " ".join(cmd),
    }
    if proc.returncode != 0:
        result["stderr"] = proc.stderr[-4000:]
    return result


def run(function: str, out_dir: Path, gcem_include: Path | None) -> list[dict]:
    inputs = CONFIG[function]["compile_probe_inputs"]
    include_dirs = [ROOT / "include", ROOT / "showcase" / "common"]
    backends = CCMATH_PATHS[function]
    if gcem_include is not None:
        include_dirs.append(gcem_include)
        backends = [*backends, GCEM_BACKENDS[function]]

    out_dir.mkdir(parents=True, exist_ok=True)

    probes = {}
    for label, evaluation, include_line, expr in backends:
        src = out_dir / f"{function}_{label.replace('/', '_')}.cpp"
        obj = out_dir / f"{function}_{label.replace('/', '_')}.o"
        src.write_text(render_probe(evaluation, include_line, expr, inputs))
        probes[label] = (evaluation, src, obj)

    metrics = {}
    if gcem_include is not None:
        samples = {CONSTANT_BASELINE: [], "gcem": []}
        for order in ((CONSTANT_BASELINE, "gcem"), ("gcem", CONSTANT_BASELINE), (CONSTANT_BASELINE, "gcem")):
            for label in order:
                _, src, obj = probes[label]
                samples[label].append(compile_probe(src, obj, include_dirs))

        for label, measurements in samples.items():
            failure = next((sample for sample in measurements if not sample["compile_ok"]), None)
            metrics[label] = failure if failure is not None else {
                **measurements[-1],
                "compile_seconds": fmean(sample["compile_seconds"] for sample in measurements),
            }

        baseline = metrics[CONSTANT_BASELINE]
        gcem = metrics["gcem"]
        if (not baseline["compile_ok"] or not gcem["compile_ok"]
                or gcem["compile_seconds"] > GCEM_COMPILE_LIMIT * baseline["compile_seconds"]):
            del probes["gcem"]

    rows = []
    for label, (evaluation, src, obj) in probes.items():
        measurement = metrics[label] if label in metrics else compile_probe(src, obj, include_dirs)
        rows.append({"function": function, "backend": label, "evaluation": evaluation, **measurement})

    return rows


def main() -> int:
    parser = argparse.ArgumentParser(description="Measure showcase compile probes")
    parser.add_argument("--function", choices=["sqrt", "sin", "all"], default="all")
    parser.add_argument("--out-dir", type=Path, default=SHOWCASE / "compile_time" / "probes")
    parser.add_argument("--json-out", type=Path, default=SHOWCASE / "reports" / "compile" / "compile.json")
    parser.add_argument("--gcem-include", type=Path, default=None)
    parser.add_argument("--build-dir", type=Path, default=None, help="Used to locate GCEM headers when --gcem-include is omitted")
    args = parser.parse_args()

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from paths import find_build_dir, gcem_include_dir

    gcem_include = args.gcem_include
    if gcem_include is None:
        gcem_include = gcem_include_dir(find_build_dir(args.build_dir))

    functions = ["sqrt", "sin"] if args.function == "all" else [args.function]
    all_rows: list[dict] = []
    for fn in functions:
        all_rows.extend(run(fn, args.out_dir / fn, gcem_include))

    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(all_rows, indent=2) + "\n")
    print(f"wrote {args.json_out} rows={len(all_rows)}")
    return 0 if all(row.get("compile_ok", False) for row in all_rows) else 1


if __name__ == "__main__":
    sys.exit(main())
