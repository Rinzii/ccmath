#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Generate and verify the regular parts of the binary64 tangent."""
import argparse
from fractions import Fraction as Q
from math import comb, factorial
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[3] / "include/ccmath/math/trig/__tan"
HEADER = SRC / "tan_table.hpp"
EPS = Q(1, 2**52)  # one binary64 ulp in any rounding mode
GRID = Q(1, 2**24)
WIDTH = Q(1, 128) + GRID  # incl. the truncation before index rounding


def require(condition, message):
    if not condition:
        raise ArithmeticError(message)


def rows(lines):
    pairs = [line.split() for line in lines]
    require(len(pairs) == 102*16, "unexpected Sollya output")
    for start in range(0, len(pairs), 16):
        row = pairs[start:start+16]
        require([k for k, _ in row] == ["CENTER"] + 3*["HIGH", "LOW"] + 9*["LOW"], "invalid row")
        yield [Q(float.fromhex(value)) for key in ("CENTER", "HIGH", "LOW") for k, value in row if k == key]


def format_table(data):
    def literals(values):
        return ", ".join(float(x).hex() for x in values)

    result = """/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

// Regenerate with python3 tools/proofs/math/trig/tan_table.py --generate
namespace ccm::_internal::gen::tan_detail
{
    struct Expansion
    {
        double center;
        double hi[3];
        double lo[12];
    };

    // clang-format off
    alignas(128) inline constexpr Expansion TANGENT[] = {
""".replace("    ", "\t")
    for j, row in enumerate(data):
        if j % 51 == 0:
            result += "\t\t// " + ("1/x - cot(x)" if j else "tan(x) - x") + "\n"
        result += "\t\t{" + literals(row[:1]) + ", {" + literals(row[1:4]) + "},\n"
        result += "\t\t {" + literals(row[4:8]) + ",\n"
        result += "\t\t  " + literals(row[8:12]) + ",\n"
        result += "\t\t  " + literals(row[12:]) + "}},\n"
    return result + "\t};\n\t// clang-format on\n} // namespace ccm::_internal::gen::tan_detail\n"


def generated():
    text = subprocess.run(["sollya", "--warnonstderr", "--noprompt", str(HERE / "tan_table.sollya")],
                          check=True, stdout=subprocess.PIPE, text=True).stdout
    return list(rows(text.splitlines()))


def read_table():
    text = HEADER.read_text(encoding="utf-8")
    items = re.findall(r"-?0x[\da-f]+\.[\da-f]+p[+-]\d+", text)
    require(len(items) == 102*16, "wrong number of table entries")
    data = [[Q(float.fromhex(x)) for x in items[j:j+16]] for j in range(0, len(items), 16)]
    require(text == format_table(data), "invalid table layout or inexact literal")
    return data


class Bound:
    """Bound the magnitude and absolute error with one rounding per operation."""
    def __init__(self, value, error=0):
        self.mag, self.err = abs(Q(value)), Q(error)

    def __add__(self, other):
        m = self.mag + other.mag
        e = self.err + other.err
        return Bound(m, e + EPS*(m+e))

    def __mul__(self, other):
        m = self.mag * other.mag
        e = self.mag*other.err + self.err*(other.mag + other.err)
        return Bound(m, e + EPS*(m+e))


def evaluation(center, high, low):
    """Check the exact high quadratic, then bound its low correction."""
    constant, linear, square = map(abs, high)
    require(all((v*2**(54-24*j)).denominator == 1 for j, v in enumerate(high)), "grid mismatch")
    # The coarse argument and center share a grid so the leading quadratic fits exactly.
    slope = linear + square*WIDTH
    require(slope < 2 and constant + slope*WIDTH < Q(1, 2), "inexact high part")
    # Sterbenz gives an exact subtraction for each nonzero center.
    t = Bound(WIDTH)
    fine = Bound(GRID)
    z = t*t
    z2 = z*z
    lo = list(map(Bound, low))

    def tail(j):
        return (lo[j]+z*lo[j+2]) + z2*((lo[j+4]+z*lo[j+6]) + z2*lo[j+8])

    lower = (lo[0]+t*lo[1]) + fine*(Bound(slope)+t*Bound(square))
    return lower + z*(tail(2)+t*tail(3))


def product(p, q):
    result = [Q(0)]*(len(p)+len(q)-1)
    for i, a in enumerate(p):
        for j, b in enumerate(q):
            result[i+j] += a*b
    return result


def approximation(center, high, low, pole):
    """Bound the polynomial against entire functions in centered coordinates."""
    def shift(a):
        return [sum(a[k]*comb(k, j)*center**(k-j) for k in range(j, len(a))) for j in range(len(a))]

    p = low[:]
    for j, v in enumerate(high):
        p[j] += v
    terms = 17
    sinc = [Q((-1)**(i//2), factorial(i+1)) if i % 2 == 0 else Q(0) for i in range(2*terms-1)]
    cosine = [(i+1)*v for i, v in enumerate(sinc)]
    if pole:
        # Shifting the coefficients removes the singularity at zero.
        exact = shift([a-b for a, b in zip(sinc[1:], cosine[1:])])
        poly = product(shift(sinc), p)
    else:
        p[0] += center
        p[1] += 1
        exact = shift([Q(0)] + sinc)
        poly = product(shift(cosine), p)
    norm = sum(abs((exact[j] if j < len(exact) else 0)-v)*WIDTH**j for j, v in enumerate(poly))
    # On this interval both cos and sinc exceed 2/3 so division costs at most a factor of 3/2.
    require(center + WIDTH < Q(4, 5), "outside sine/cosine domain")
    require(sum(abs(v)*WIDTH**j for j, v in enumerate(p)) < 2, "large polynomial")
    return Q(3, 2)*(norm + Q(5, factorial(2*terms)))


def verify(data):
    for j, row in enumerate(data):
        center, high, low = row[0], row[1:4], row[4:]
        pole = j >= 51
        require(center == Q(j % 51, 64), "wrong center")
        a = approximation(center, high, low, pole)
        l = evaluation(center, high, low)
        # At the origin every error term contains a factor of r.
        if not center and not pole:
            require(not any(high+low[:3]), "missing factor at zero")
        inv = Q(3, 2)*(center+WIDTH) if pole else (1/(center-WIDTH) if center else 1/WIDTH)
        require(inv*a < Q(1, 2**68), "large approximation error")
        require(l.mag < Q(1, 2**19), "absolute low part")
        require(inv*l.mag < Q(1, 2**15), "large correction")
        require(inv*(a + l.err + 2*EPS*l.mag) < Q(1, 2**64), "large evaluation error")
    print("tan local polynomial: 102 intervals, relative approximation < 2^-68, evaluated < 2^-64")


def reconstruction():
    # The fixed-point reduction only reaches this kernel for |r| >= 2^-27.
    reduction = Q(1, 2**72)
    require(Q(16, 2**(124-27)) + Q(8, 2**90) + 20*EPS*Q(1, 2**26) < reduction,
            "insufficient angular accuracy")
    # Splitting both operands at 26 bits keeps the leading product exact without FMA.
    cross = 2*(1+EPS)*Q(1, 2**25)
    split = ((1+EPS)**2-1)*cross + EPS*(EPS + 3*EPS*cross)
    inverse = 2*(split + 5*EPS**2)  # cot(r) >= 2/(3r)
    # The final bound includes rounding both endpoints of the interval.
    correction = 3*8*EPS*Q(1, 2**19)
    rest = 4*reduction + inverse + correction + 4096*EPS**2
    # |q| >= (1-2^-14)|f|. Check containment before the final rounding.
    require(Q(1, 2**64) + rest < (1-Q(1, 2**14))*Q(1, 2**63), "Ziv radius insufficient")
    print("tan reconstruction: polynomial + reduction + reciprocal + correction inside 2^-63 |q|")


def bind(source):
    plain = re.sub(r"\s+", "", re.sub(r"//.*", "", source))
    for term in [
        "scaled = static_cast<std::int32_t>(magnitude * 0x1p24)",
        "index = (static_cast<unsigned>(scaled) + (1U << 17)) >> 18",
        "TANGENT[index + 51 * pole]",
        "slope = poly.hi[1] + poly.hi[2] * t_hi",
        "high = poly.hi[0] + slope * t_hi",
        "(lo[0] + t * lo[1]) + fine * (slope + t * poly.hi[2])",
        "lower + regular_tail(t, lo)",
        "multiply_add(a, Pack::load(lo + 4), Pack::load(lo + 2))",
        "multiply_add(a, Pack::load(lo + 8), Pack::load(lo + 6))",
        "multiply_add(a2, multiply_add(a2, Pack::load(lo + 10), w), u)",
        "z * (tails.first() + t * tails.second())",
        "(lo[2] + z * lo[4]) + z2 * ((lo[6] + z * lo[8]) + z2 * lo[10])",
        "(lo[3] + z * lo[5]) + z2 * ((lo[7] + z * lo[9]) + z2 * lo[11])",
        "z * (even + t * odd)",
        "inverse = -1.0 / r", "inverse * support::product_residual(r, inverse, 1.0)",
        "q = leading + h", "error = (leading - q) + h",
        "tail * (q * q + 1.0) + ((leading_lo + l) + error)",
        "radius = Bits::abs_value(q) * 0x1p-63",
        "lower_bound = q + (correction - radius)", "upper_bound = q + (correction + radius)",
        "if (CCM_UNLIKELY(lower_bound != upper_bound))",
        "return evaluate(num, r, tail, k, COEFFS, COEFFS_LO)",
        "abs_value(reduced.hi) >= 0x1p-27",
        "static_cast<unsigned>(exponent + 27) < 49U",
        "if (exponent >= -1)",
        "k = _internal::impl::sincos_double_detail::sincos_range_reduction_small<2, true>(x, r, &tail)",
    ]:
        require(re.sub(r"\s+", "", term) in plain, "unbound tangent operation: " + term)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true", help="also compare with Sollya's output")
    parser.add_argument("--generate", action="store_true", help="regenerate the C++ table with Sollya")
    args = parser.parse_args()
    if args.generate or args.sollya:
        data = generated()
        verify(data)
        if args.generate:
            HEADER.write_text(format_table(data), encoding="utf-8")
        require(read_table() == data, "Sollya differs from the stored rows")
    else:
        data = read_table()
        verify(data)
    reconstruction()
    source = (SRC / "kernel.hpp").read_text(encoding="utf-8")
    bind(source)
    for broken in [source.replace("0x1p-63;", "0x1p-68;"), source.replace("51 * pole", "50 * pole")]:
        try:
            bind(broken)
        except ArithmeticError:
            continue
        raise ArithmeticError("accepted an invalid tangent operation")


if __name__ == "__main__":
    main()
