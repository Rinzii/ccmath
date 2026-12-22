#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Generate gamma coefficients using MPFR through gmpy2."""

import argparse
from pathlib import Path

import gmpy2 as mp

mp.get_context().precision = 640
CHECK = False
R = mp.mpfr


def interpolate(f, radius, count):
    # Roots of T_count on [-radius, radius], then Newton divided differences.
    x = [radius * mp.cos((2 * j + 1) * mp.const_pi() / (2 * count)) for j in range(count)]
    a = [f(t) for t in x]
    for i in range(1, count):
        for j in range(count - 1, i - 1, -1):
            a[j] = (a[j] - a[j - 1]) / (x[j] - x[j - i])
    for i in range(count - 2, -1, -1):
        for j in range(i, count - 1):
            a[j] -= x[i] * a[j + 1]
    return a


def pair(v, p):
    h = R(v, p)
    return h, R(v - h, p)


def hd(x):
    return float(x).hex() if x else "0.0"


def ld(x):
    return format(x, "a") + "L" if x else "0.0L"


def derivative_bound(a, b, degree, root=None):
    """Bound |F^(degree)| / degree! on [a, b] with a > 0."""
    if root is None:
        # Replacing exp(-t) by one on (0, 1) gives an upper bound for the differentiated Euler integral.
        tail = min(mp.gamma(b + s) / R(s)**degree for s in range(1, degree + 2))
        return 1 / a**(degree + 1) + tail

    # Integrating psi from the root removes the singularity in log(Gamma(x))/(x - root).
    return (1 + a / (degree - 1)) / ((degree + 1) * min(root, a) * a**degree)


def interpolation_bound(c, x, radius, root=None):
    # The divided difference uses one more derivative than the interpolating polynomial.
    n = len(c)
    return derivative_bound(x - radius, x + radius, n + 1, root) * radius**(n + 1) / 2**(n - 1)


def kernel_bound(value, c, x, r, root, high, low, count):
    # Counting the multiply and add separately also covers evaluation without FMA.
    u = R(2)**-52
    def madd(a, x, b):
        v, e = a
        w, f = x
        y, g = b
        product = (v + e) * (w + f)
        error = v * f + w * e + e * f + u * product + g
        return v * w + y, error + u * (v * w + y + error)

    def exact(x):
        return abs(x), R(0)

    h, l = R(high), R(low, 53)
    q = [R(t, 53) for t in c[:count]]
    error = interpolation_bound(c, x, r, root) + abs(value - h - l)
    error += sum(abs(t - (q[j] if j < count else 0)) * r**(j + 1) for j, t in enumerate(c))
    # Include the terms omitted by the shorter binary32 polynomial.
    a, b = exact(q[-2]), exact(q[-1])
    z = r*r, u*r*r
    for j in range(count - 4, -1, -2):
        a = madd(z, a, exact(q[j]))
        b = madd(z, b, exact(q[j+1]))
    low_mag, low_error = madd(exact(r), madd(exact(r), b, a), exact(l))

    if root:
        # The distance from the root is exact throughout the selected binade.
        low_error += u * (low_mag + low_error)
        small = abs(h) * R(2)**-26
        low_error += u * small + u * ((1 + u) * small + low_mag + low_error)
        # In binary32 the final products may both round in binary64.
        if count == 6:
            low_error += u * abs(h)
        # Q is increasing and its only other zero is outside the bin.
        endpoint = x + r if root == 1 else x - r
        lower = abs(mp.lngamma(endpoint) / (endpoint - root))
    else:
        # The tangent to log(Gamma) is a lower bound by convexity.
        lower = value * mp.exp(-abs(mp.digamma(x)) * r)
    before = (error + low_error) / lower
    if count == 6:
        # The binary32 path rounds the final addition in binary64 first.
        before += u * (1 + before)
    return error / lower, before


def report(name, stats):
    for count, values in stats.items():
        approx, kernel = map(max, zip(*values))
        # The final rounding can add another ulp.
        if kernel >= R(2)**(-28 if count == 6 else -52):
            raise ArithmeticError(f"{name} degree {count} exceeds its evaluation budget")
        print(f"{name} n={count}: relative approximation {float(approx):.5g}, "
              f"before final addition {float(kernel):.5g}")


def center_table(function, bins, n, name):
    rows = []
    stats = {6: [], n: []}
    for k in range(4*bins + 1):
        power = R(2)**(k // bins - 1)
        x = power * (1 + R(k % bins) / bins)
        radius = min(power, 4) / (2*bins)
        root = 1 if x < R("1.5") else 2
        def local(u):
            if name == "LGAMMA":
                return mp.digamma(u) if u == root else function(u) / (u - root)
            return function(u)
        value = local(x)
        c = interpolate(lambda d: (local(x + d) - value) / d, radius, n)
        high = R(value, 26 if name == "LGAMMA" else 53)
        low = value - high
        if CHECK:
            for count, values in stats.items():
                values.append(kernel_bound(value, c, x, radius, root if name == "LGAMMA" else None, high, low, count))
        rows.append("{" + ", ".join(map(hd, [high, low] + c)) + "}")
    if CHECK:
        report(name, stats)
    return "inline constexpr double " + name + "[][" + str(n+2) + "] = {\n" + ",\n".join(rows) + ",\n};\n"


def wide_table(p, n):
    c = interpolate(lambda d: (mp.gamma(2 + d) - 1) / d, R("0.5"), n)
    if CHECK:
        error = interpolation_bound(c, R(2), R("0.5"))
        error += sum(abs(v - sum(pair(v, p))) * R(2)**(-j - 1) for j, v in enumerate(c))
        if error >= R(2)**(-2*p + 3):
            raise ArithmeticError(f"Γ(2+t) coefficients for p={p} lost precision")
        print(f"WIDE_GAMMA p={p}: absolute approximation {float(error):.5g}")
    rows = ["{" + ", ".join(map(ld, pair(x, p))) + "}" for x in c]
    return "inline constexpr long double WIDE_GAMMA[][2] = {\n" + ",\n".join(rows) + ",\n};\n"


def render():
    out = """/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

// Regenerate with python3 tools/proofs/math/misc/gamma.py

// clang-format off

#include "../../config/type_support.hpp"

/// \\cond CCMATH_INTERNAL
namespace ccm::_internal::impl::data
{
"""
    out += center_table(mp.gamma, 32, 10, "TGAMMA")
    out += center_table(mp.lngamma, 8, 14, "LGAMMA")
    out += "#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80\n"
    out += wide_table(64, 52)
    out += "#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)\n"
    out += wide_table(113, 86)
    out += "#endif\n} // namespace ccm::_internal::impl::data\n/// \\endcond\n// clang-format on\n"
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Check coefficients and arithmetic error estimates")
    CHECK = parser.parse_args().check
    path = Path(__file__).resolve().parents[4] / "include/ccmath/__internal/math/misc/gamma_tables.hpp"
    generated = render()
    if CHECK:
        if path.read_text(encoding="utf-8") != generated:
            raise SystemExit("Regenerate " + str(path))
        # Repeating the interpolation at higher precision checks the stability of the stored words.
        mp.get_context().precision = 896
        CHECK = False
        if render() != generated:
            raise SystemExit("Gamma coefficients changed at 896-bit working precision")
    else:
        path.write_text(generated, encoding="utf-8")
