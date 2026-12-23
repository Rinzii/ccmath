#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Recompute fixed binary64 test references with MPFR, including directed modes."""

from pathlib import Path
import re
import struct

import gmpy2 as mp

TESTS = Path(__file__).resolve().parents[3] / "tests"


def bits(x):
    return struct.unpack(">Q", struct.pack(">d", float(x)))[0]


def number(raw):
    return mp.mpfr(struct.unpack(">d", struct.pack(">Q", raw))[0])


def verify(label, modes, expected, evaluate):
    if len(expected) != len(modes):
        raise ValueError(f"{label} needs {len(modes)} results")
    for mode, reference in zip(modes, expected):
        mp.get_context().round = mode
        actual = bits(evaluate())
        if actual != reference:
            raise ValueError(f"{label}, rounding {mode}, stored {reference:#018x}, MPFR {actual:#018x}")


def trig():
    samples = (TESTS / "shared/utils/math_samples.hpp").read_text(encoding="utf-8")
    inputs = re.search(r"kAllModesProbeDouble\s*=\s*\{([^}]+)\}", samples)[1]
    inputs = [mp.mpfr(float(s)) for s in inputs.split(",")]
    tests = (TESTS / "conformance/ulp_all_modes_test.cpp").read_text(encoding="utf-8")
    modes = (mp.RoundToNearest, mp.RoundUp, mp.RoundDown, mp.RoundToZero)
    for name, func in (("Sin", mp.sin), ("Cos", mp.cos)):
        case = tests.split(f"{name}Double)", 1)[1].split("CheckTrigRounding", 1)[0]
        rows = re.findall(r"\{(-?0x[^{}]+)\}", case)
        if not inputs or len(rows) != len(inputs):
            raise ValueError(f"Missing {name} results")
        for x, row in zip(inputs, rows):
            expected = [bits(float.fromhex(s)) for s in row.split(",")]
            verify(f"{name}({x})", modes, expected, lambda: func(x))
    large = (TESTS / "src/math/trig/sin_test.cpp").read_text(encoding="utf-8")
    def literal(name):
        return float.fromhex(re.search(rf"constexpr double {name}\s*=\s*(0x[^;]+);", large)[1])
    for sign in (1, -1):
        x = mp.mpfr(sign * literal("huge"))
        verify(f"sin({x})", (mp.RoundToNearest,), [bits(sign * literal("sine"))], lambda: mp.sin(x))
        verify(f"cos({x})", (mp.RoundToNearest,), [bits(literal("cosine"))], lambda: mp.cos(x))
    return 2 * len(inputs) * len(modes) + 4


def power():
    tests = (TESTS / "src/math/power/pow_correct_rounding_test.cpp").read_text(encoding="utf-8")
    modes = (mp.RoundToNearest, mp.RoundToZero, mp.RoundUp, mp.RoundDown)
    count = 0
    for table in ("kCases", "kFastPathCases"):
        body = tests.split(f"CrCase {table}[]", 1)[1].split("};", 1)[0]
        body = re.sub(r"//[^\n]*", "", body)
        rows = re.findall(r"\{([^{}]+),\s*\{([^{}]+)\}\}", body)
        if not rows or 2 * len(rows) != body.count("}"):
            raise ValueError(f"Unexpected {table} format")
        for args, results in rows:
            x, y = (number(int(s.strip().removesuffix("ULL"), 0)) for s in args.split(","))
            expected = [int(s.strip().removesuffix("ULL"), 0) for s in results.split(",")]
            verify(f"pow({x},{y})", modes, expected, lambda: x ** y)
            count += len(modes)
    return count


def top_binade():
    """Verify the adjacent norms for (maximum/2, maximum/2) by exact squaring."""
    tests = (TESTS / "src/math/power/hypot_cbrt_test.cpp").read_text(encoding="utf-8")
    case = tests.split("HypotRoundsIntoTheTopBinade)", 1)[1].split("TEST(", 1)[0]
    pairs = re.findall(r"check\((0x[0-9a-f.]+p\+\d+)F?, (0x[0-9a-f.]+p\+\d+)F?, (true|false)\);", case)
    if len(pairs) != 2:
        raise ValueError("Missing upper-bound norm references")
    for (lower, upper, rounds_up), (p, exp) in zip(pairs, ((24, 128), (53, 1024))):
        unit = 1 << (exp - p)
        # All the operands here are finite integers, represented exactly in binary64.
        lo, hi = (int(float.fromhex(x)) for x in (lower, upper))
        a = ((1 << p) - 1) * unit // 2
        if lo % unit or hi != lo + unit or not lo**2 < 2 * a**2 < hi**2:
            raise ValueError(f"Incorrect adjacent norms at precision {p}")
        if (8 * a**2 > (lo + hi)**2) != (rounds_up == "true"):
            raise ValueError(f"Incorrect nearest norm at precision {p}")
    print("Verified adjacent binary32 and binary64 norms and rounding directions with integer squares")


def gamma_thresholds():
    """Bound the first positive overflow and its predecessor on each input grid."""
    root = TESTS.parent / "include/ccmath"
    paths = {
        "g32": root / "math/misc/__gamma/gamma_float_impl.hpp",
        "g64": root / "__internal/math/misc/gamma_double_impl.hpp",
        "log": root / "math/misc/__lgamma/lgamma_double_impl.hpp",
        "wide": root / "__internal/math/misc/gamma_extended.hpp",
    }
    inputs = [
        ("g32", mp.gamma, 24, 128, "0x1.18522p5"),
        ("g64", mp.gamma, 53, 1024, "0x1.573fae561f648p7"),
        ("log", mp.lngamma, 24, 128, "0x1.895f1cp121"),
        ("log", mp.lngamma, 53, 1024, "0x1.754d9278b51a8p1014"),
        ("wide", mp.gamma, 64, 16384, "0x6.db8c603359a9711p+8"),
        ("wide", mp.gamma, 113, 16384, "0x6.db8c603359a971081bc4a2e9dfd4p+8"),
        ("wide", mp.lngamma, 64, 16384, "0x5.c6aa645fffef5fa8p+16368"),
        ("wide", mp.lngamma, 113, 16384, "0x5.c6aa645fffef5fa912b9b480f7d8p+16368"),
    ]
    mp.set_context(mp.context(precision=384))
    for key, func, precision, exponent, literal in inputs:
        source = paths[key].read_text(encoding="utf-8")
        if key == "wide":
            pattern = r"T\(" + re.escape(literal) + r"L\)"
        else:
            pattern = r"x\s*>=\s*" + re.escape(literal) + ("F" if precision == 24 else "") + r"\b"
        if not re.search(pattern, source):
            raise ValueError(f"Missing {literal} in {paths[key]}")
        x = mp.mpfr(literal)
        step = mp.mpfr(2) ** (mp.get_exp(x) - precision)
        if not mp.is_integer(x / step):
            raise ValueError(f"Input {literal} is not representable")
        limit = mp.mpfr(2) ** exponent
        unit = mp.mpfr(2) ** (exponent - precision)
        mp.get_context().round = mp.RoundUp
        if func(x - step) > limit - unit:
            raise ValueError(f"Predecessor of {literal} may exceed max")
        mp.get_context().round = mp.RoundDown
        if func(x) <= limit - unit / 2:
            raise ValueError(f"{literal} may round to a finite value in nearest mode")
    print(f"Verified {len(inputs)} gamma overflow boundaries with directed MPFR bounds")


if __name__ == "__main__":
    top_binade()
    gamma_thresholds()
    # Match the destination precision, exponent range and subnormal rounding.
    mp.set_context(mp.ieee(64))
    print(f"Verified {trig()} trigonometric and {power()} power references with MPFR")
