#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Recompute fixed binary64 test references with MPFR, including directed modes."""

import struct

import gmpy2 as mp

from cpp_source import children, find, function, identifier, initializer, numbers, parse, scalar, text
from proof_sources import sources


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
    samples = parse(sources.test_source("math_samples.hpp"))
    inputs = [mp.mpfr(float(x)) for x in numbers(initializer(samples, "kAllModesProbeDouble"))]
    tests = parse(sources.test_source("ulp_all_modes_test.cpp"))
    modes = (mp.RoundToNearest, mp.RoundUp, mp.RoundDown, mp.RoundToZero)

    for name, func in (("Sin", mp.sin), ("Cos", mp.cos)):
        case = function(tests, name + "Double")
        table, = children(initializer(case, "expected"))
        rows = children(table)

        if not inputs or len(rows) != len(inputs):
            raise ValueError(f"Missing {name} results")

        for x, row in zip(inputs, rows):
            expected = [bits(float.fromhex(s)) for s in numbers(row)]
            verify(f"{name}({x})", modes, expected, lambda: func(x))

    large = parse(sources.test_source("sin_test.cpp"))
    huge, sine, cosine = (float.fromhex(scalar(large, key)) for key in ("huge", "sine", "cosine"))

    for sign in (1, -1):
        x = mp.mpfr(sign * huge)
        verify(f"sin({x})", (mp.RoundToNearest,), [bits(sign * sine)], lambda: mp.sin(x))
        verify(f"cos({x})", (mp.RoundToNearest,), [bits(cosine)], lambda: mp.cos(x))

    return 2 * len(inputs) * len(modes) + 4


def power():
    tests = parse(sources.test_source("pow_correct_rounding_test.cpp"))
    modes = (mp.RoundToNearest, mp.RoundToZero, mp.RoundUp, mp.RoundDown)
    count = 0

    for table in ("kCases", "kFastPathCases"):
        rows = children(initializer(tests, table, array=True))

        if not rows:
            raise ValueError(f"Missing {table} references")

        for row in rows:
            a, b, results = children(row)
            x, y = (number(int(text(arg).removesuffix("ULL"), 0)) for arg in (a, b))
            expected = [int(word.removesuffix("ULL"), 0) for word in numbers(results)]
            verify(f"pow({x},{y})", modes, expected, lambda: x ** y)
            count += len(modes)

    return count


def top_binade():
    """Verify the adjacent norms for (maximum/2, maximum/2) by exact squaring."""
    tests = parse(sources.test_source("hypot_cbrt_test.cpp"))
    case = function(tests, "HypotRoundsIntoTheTopBinade")
    pairs = [children(call.child_by_field_name("arguments")) for call in find(case, "call_expression")
             if identifier(call.child_by_field_name("function")) == "check"]

    if len(pairs) != 2:
        raise ValueError("Missing upper-bound norm references")

    for (lower, upper, rounds_up), (p, exp) in zip(pairs, ((24, 128), (53, 1024))):
        unit = 1 << (exp - p)

        # All the operands here are finite integers, represented exactly in binary64.
        lo, hi = (int(float.fromhex(text(x).removesuffix("F"))) for x in (lower, upper))

        if rounds_up.type not in ("true", "false"):
            raise ValueError("Expected a boolean rounding direction")

        a = ((1 << p) - 1) * unit // 2

        if lo % unit or hi != lo + unit or not lo**2 < 2 * a**2 < hi**2:
            raise ValueError(f"Incorrect adjacent norms at precision {p}")

        if (8 * a**2 > (lo + hi)**2) != (rounds_up.type == "true"):
            raise ValueError(f"Incorrect nearest norm at precision {p}")

    print("Verified adjacent binary32 and binary64 norms and rounding directions with integer squares")


def overflow_cutoff(source, name):
    limits = []

    for definition in find(parse(source), "function_definition"):
        if identifier(definition) != name:
            continue

        for branch in find(definition, "if_statement"):
            body = branch.child_by_field_name("consequence")
            statements = children(body) if body.type == "compound_statement" else [body]

            if len(statements) != 1 or statements[0].type != "return_statement":
                continue

            call, = children(statements[0])

            if call.type != "call_expression" or identifier(call.child_by_field_name("function")) != "overflow_result":
                continue

            for comparison in find(branch.child_by_field_name("condition"), "binary_expression"):
                limit = comparison.child_by_field_name("right")

                if (text(comparison.child_by_field_name("operator")) == ">=" and
                        text(comparison.child_by_field_name("left")) == "x" and limit.type == "number_literal"):
                    limits.append(text(limit).removesuffix("F"))

    cutoff, = limits

    return cutoff


def gamma_thresholds():
    """Bound the first positive overflow and its predecessor on each input grid."""
    logarithm = sources.header("lgamma_double_impl.hpp")
    inputs = [
        (mp.gamma, 24, 128, overflow_cutoff(sources.header("gamma_float_impl.hpp"), "gamma_float_impl")),
        (mp.gamma, 53, 1024, overflow_cutoff(sources.header("gamma_double_impl.hpp"), "gamma_double_impl")),
        (mp.lngamma, 24, 128, overflow_cutoff(logarithm, "lgamma_float_impl")),
        (mp.lngamma, 53, 1024, overflow_cutoff(logarithm, "lgamma_double_impl")),
    ]
    wide = parse(sources.header("gamma_extended.hpp"))

    for name, func in (("evaluate", mp.gamma), ("stirling", mp.lngamma)):
        choice = initializer(function(wide, name), "overflow")

        for precision, arm in ((64, "consequence"), (113, "alternative")):
            literal, = children(choice.child_by_field_name(arm).child_by_field_name("arguments"))
            inputs.append((func, precision, 16384, text(literal).removesuffix("L")))

    mp.set_context(mp.context(precision=384))

    for func, precision, exponent, literal in inputs:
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
