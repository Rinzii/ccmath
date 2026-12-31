# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Run the Gappa circuits and emit their largest absolute endpoints as exact dyadics."""

import itertools
import sys
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
from pathlib import Path

from ccmath_proofs import compile_template
from ccmath_proofs.gappa_intervals import query_intervals

HERE = Path(__file__).resolve().parent

MODES = ("ne", "up", "dn", "zr")
MIRROR = {"up": "dn", "dn": "up", "ne": "ne", "zr": "zr"}
BUCKETS = (("1", "1.25"), ("1.25", "1.5"), ("1.5", "1.75"), ("1.75", "2"))
LOG_ROUNDS = {f"I{i}": ("rnd", "") for i in range(6)}
EXP_ROUNDS = {f"I{i}": ("rq" if i < 7 else "re", "") for i in range(9)}


def run(job):
    template, bindings, names, bucket = job
    goal = template.render(bindings)
    bounds = query_intervals(goal, names)

    return bucket, {name: max(abs(lo), abs(hi)) for name, (lo, hi) in bounds.items()}


def masks(slots, quick):
    # The quick sweep uses only the all-unfused and all-fused circuits.
    choices = slots.values()
    combinations = zip(*choices) if quick else itertools.product(*choices)

    return (dict(zip(slots, mask)) for mask in combinations)


def cases(quick, zmax, mid, coeffs):
    log = compile_template(
        (HERE / "log.g.in").read_text(encoding="utf-8"),
        "gappa",
        choices={"mode": MODES, **LOG_ROUNDS},
    )
    exp = compile_template(
        (HERE / "exp.g.in").read_text(encoding="utf-8"),
        "gappa",
        choices={"mode": MODES, "mode_e": MODES, **EXP_ROUNDS},
    )
    c = dict(zip((f"C{i}" for i in range(1, 7)), coeffs[:6]))
    k = dict(zip(("K1h", "K1l", "K2", "K3", "K4", "K5", "K6"), coeffs[6:]))

    for mode in MODES:
        for rounds in masks(LOG_ROUNDS, quick):
            yield log, {**c, **rounds, "mode": mode, "mid_max": mid}, ("E", "lop"), None

        for sign_mode in sorted({mode, MIRROR[mode]}):
            for rounds in masks(EXP_ROUNDS, quick):
                for bucket, (lo, hi) in enumerate(BUCKETS):
                    bindings = {
                        **k,
                        **rounds,
                        "mode": mode,
                        "mode_e": sign_mode,
                        "zmax": zmax,
                        "elo": lo,
                        "ehi": hi,
                    }
                    yield exp, bindings, ("D", "rl", "wh"), bucket


def main():
    mode, zmax, mid, *coeffs = sys.argv[1:]

    if mode not in ("quick", "full") or len(coeffs) != 13:
        raise ValueError(
            "Expected the sweep mode, two endpoints and thirteen C++ coefficients"
        )

    maxima = {}
    counts = [0, 0]

    with ThreadPoolExecutor(max_workers=8) as pool:
        for bucket, bounds in pool.map(run, cases(mode == "quick", zmax, mid, coeffs)):
            counts[bucket is not None] += 1

            for name, value in bounds.items():
                key = (name, bucket if name in ("D", "rl") else None)
                maxima[key] = max(maxima.get(key, 0), value)

    keys = [("E", None), ("wh", None)] + [
        (name, i) for i in range(4) for name in ("D", "rl")
    ]
    print(*counts)

    for key in keys:
        value = Fraction(maxima[key])
        print(f"{value.numerator}b-{value.denominator.bit_length() - 1}")


if __name__ == "__main__":
    main()
