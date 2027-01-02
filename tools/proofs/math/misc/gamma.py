#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Generate gamma coefficients using MPFR through gmpy2."""

import argparse
import sys
from pathlib import Path

import gmpy2 as mp

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from proof_sources import generation, sources

HEADER = sources.generated_header("gamma_tables.hpp", "gamma_extended.hpp")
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


def center_table(function, bins, n, name, check):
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

        if check:
            for count, values in stats.items():
                values.append(kernel_bound(value, c, x, radius, root if name == "LGAMMA" else None, high, low, count))

        rows.append("{" + ", ".join(map(hd, [high, low] + c)) + "}")

    if check:
        report(name, stats)

    return ",\n".join(rows) + ","


def wide_table(p, n, check):
    c = interpolate(lambda d: (mp.gamma(2 + d) - 1) / d, R("0.5"), n)

    if check:
        error = interpolation_bound(c, R(2), R("0.5"))
        error += sum(abs(v - sum(pair(v, p))) * R(2)**(-j - 1) for j, v in enumerate(c))

        if error >= R(2)**(-2*p + 3):
            raise ArithmeticError(f"Γ(2+t) coefficients for p={p} lost precision")

        print(f"WIDE_GAMMA p={p}: absolute approximation {float(error):.5g}")

    rows = ["{" + ", ".join(map(ld, pair(x, p))) + "}" for x in c]

    return ",\n".join(rows) + ","


def render(precision=640, *, check=False):
    with mp.context(precision=precision):
        return generation.render_table(
            HEADER, __file__,
            tgamma=center_table(mp.gamma, 32, 10, "TGAMMA", check),
            lgamma=center_table(mp.lngamma, 8, 14, "LGAMMA", check),
            wide64=wide_table(64, 52, check),
            wide113=wide_table(113, 86, check),
        )


def generated_files():
    return {HEADER: render()}


def coefficients(source):
    from cpp_source import children, initializers, numbers, parse

    root = parse(source)

    for name, element in (("TGAMMA", "double"), ("LGAMMA", "double"), ("WIDE_GAMMA", "long double")):
        for table in initializers(root, name, array=True, element=element):
            yield [[R(x.removesuffix("L"), 640) for x in numbers(row)] for row in children(table)]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Also verify arithmetic error estimates and interpolation stability")

    if parser.parse_args().check:
        expected = list(coefficients(render(check=True)))

        if len(expected) != 4 or list(coefficients(HEADER)) != expected:
            raise SystemExit("Regenerate " + str(HEADER))

        # Repeating the interpolation at higher precision checks the stability of the stored words.
        if list(coefficients(render(896))) != expected:
            raise SystemExit("Gamma coefficients changed at 896-bit working precision")
    else:
        generation.update(generated_files(), check=True)
