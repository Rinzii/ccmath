#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Check the stored coefficients before range reduction and floating-point evaluation."""
import argparse
import re
import subprocess
import sys
from fractions import Fraction as Q
from math import comb, factorial
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2] / "include" / "ccmath"
INTERNAL = ROOT / "__internal" / "math"
TRIG = INTERNAL / "trig"


def value(token):
    token = token.strip().rstrip("L")
    if "0x" not in token:
        return Q(token)
    mantissa, exponent = token.split("p")
    places = len(mantissa.partition(".")[2])
    return int(mantissa.replace(".", ""), 16) * Q(2) ** (int(exponent) - 4 * places)


def array(path, name, length, index=0):
    source = path.read_text(encoding="utf-8")
    pattern = r"\b" + name + r"\s*(?:\[\w*\]\s*)+(?:=\s*)?\{(.*?)\};"
    body = re.findall(pattern, source, re.S)[index]
    items = re.sub(r"//[^\n]*|[{}]", "", body).split(",")
    result = [value(item) for item in items if item.strip()]
    if len(result) != length:
        raise ValueError(f"expected {length} coefficients in {path} {name}, found {len(result)}")
    return result


def regenerate(name):
    result = subprocess.run(["sollya", "--warnonstderr", "--noprompt", str(HERE / name)],
                            stdout=subprocess.PIPE, text=True, check=True)
    return [line.split() for line in result.stdout.splitlines() if line]


def check(name, expected, actual):
    if expected != actual:
        raise ValueError(f"{name} coefficients differ from Sollya output")
    print(f"{name} verified {len(actual)} literals")


def coefficients(sollya):
    sc = TRIG / "sincos_double_data.hpp"
    inverse = TRIG / "inv_trig_data.hpp"
    fits = {
        "sc": array(sc, "POLY", 8),
        "wide": array(sc, "WIDE_POLY", 34),
        "asin": array(inverse, "k_asin_coeffs", 13),
        "asinf": array(inverse, "k_asinf_coeffs", 11),
        "sinh": array(INTERNAL / "hyper" / "sinh_cosh.hpp", "c", 7),
        "inv64": array(inverse, "WIDE_INVERSE", 34, 1),
        "inv113": array(inverse, "WIDE_INVERSE", 60),
        "exp2": array(INTERNAL / "expo" / "exp2_data.hpp", "poly", 6),
        "cot": array(ROOT / "math" / "trig" / "__tan" / "kernel.hpp", "c", 8),
    }
    if sollya:
        trig = regenerate("trig/sincos.sollya")
        inverse_literal = re.search(r"EIGHT_OVER_PI\s*=\s*(\S+);", sc.read_text(encoding="utf-8"))[1]
        for tag, entries in (("MPI", array(sc, "MPI", 3)), ("NEAR", array(sc, "MPI_NEAR", 3)),
                             ("INVERSE", [value(inverse_literal)])):
            check(tag, [value(t) for row in trig if row[0] == tag for t in row[1:]], entries)
        for tag, head, a in [("SC", 1, fits["sc"]), ("WIDE", 0, fits["wide"]),
                             ("PI32", 0, array(sc, "quadrant", 34))]:
            pairs = [value(t) for row in trig if row[0] == tag and row[1] != "TRUNC" for t in row[1:]]
            if tag == "PI32":
                pairs += [Q(1), Q(0)]
            check(tag, pairs[head * 2:], a)
        inv = regenerate("extended.sollya")
        check("inverse", [value(t) for row in inv if row[0] == "INV" for t in row[1:]],
              fits["inv64"] + fits["inv113"])
        for path, tag, degrees in [
            ("trig/tanf.sollya", "COT", [(8, "cot")]),
            ("asin_sinh.sollya", "FIT", [(12, "asin"), (10, "asinf"), (6, "sinh")]),
        ]:
            rows = regenerate(path)
            for degree, key in degrees:
                check(key, [value(row[2]) for row in rows if row[0] == tag
                            and value(row[1]) == degree], fits[key])
        rows = regenerate("expo/exp2f.sollya")
        table = (INTERNAL / "expo/exp2_data.hpp").read_text(encoding="utf-8")
        block = table.split("tab[shifted_table_bits] = {", 1)[1].split("};", 1)[0]
        check("exp2 table", [value(row[1]) for row in rows if row[0] == "TABLE"],
              [int(s, 16) for s in re.findall(r"0x[\da-f]+", block)])
        check("exp2", [value(row[2]) for row in rows if row[0] == "COEFF"][-6:], fits["exp2"])
    return fits


def enclose(name, poly, end, tail, bits):
    """Bound the polynomial on [0, end] by subdividing its Bernstein coefficients."""
    n = len(poly) - 1
    scaled = [p * end**k / comb(n, k) for k, p in enumerate(poly)]
    hull = [sum(comb(i, k) * scaled[k] for k in range(i + 1)) for i in range(n + 1)]
    target = Q(1, 2**bits) - tail

    def prove(coeff, depth):
        if max(map(abs, coeff)) < target:
            return
        if depth == 0 or abs(coeff[0]) >= target or abs(coeff[-1]) >= target:
            raise ArithmeticError(f"failed to enclose {name} below 2^-{bits}")
        left, right = [coeff[0]], [coeff[-1]]
        while len(coeff) > 1:
            coeff = [(x + y) / 2 for x, y in zip(coeff, coeff[1:])]
            left.append(coeff[0])
            right.append(coeff[-1])
        prove(left, depth - 1)
        prove(right[::-1], depth - 1)

    prove(hull, 12)
    print(f"{name:20} approximation error < 2^-{bits}")


def series(name, coefficients, end, bits, terms):
    # The first omitted term bounds the sine and cosine tails. Each subsequent sinh term is less than half the preceding one.
    def taylor(j):
        if name.startswith("asin"):
            return Q(comb(2*j, j), (2*j+1) * 4**j)
        if name.startswith("atan"):
            return Q((-1)**j, 2*j+1)
        if name == "sinh":
            return Q(1, factorial(2*j+1))
        return Q((-1)**j, factorial(2*j + int(name.startswith("sinc"))))

    poly = [Q(1)] + coefficients + [Q(0)] * (terms - len(coefficients) - 1)
    diff = [c - taylor(j) for j, c in enumerate(poly)]
    tail = abs(taylor(terms)) * end**terms
    if name == "sinh":
        tail *= 2
    elif name.startswith(("asin", "atan")):
        tail /= 1 - end
    enclose(name, diff, end, tail, bits)


def exp2(coefficients):
    # Using ln 2 = 2 atanh(1/3) bounds the omitted tail by (9/4) 3^-65 / 65.
    log2 = sum(Q(2, (2*j+1) * 3**(2*j+1)) for j in range(32))
    poly = [Q(1)] + coefficients + [Q(0)] * 4
    diff = [c - log2**j / factorial(j) for j, c in enumerate(poly)]
    tail = Q(2, 32**11 * factorial(11)) + Q(1, 2**106)
    for sign in [-1, 1]:
        enclose(f"exp2 sign {sign}", diff, Q(sign, 32), tail, 56)


def cot(coefficients):
    # |p - cos/sinc| <= (5/4)|p*sinc - cos| since sinc > 4/5.
    end = Q(785399, 1000000)**2
    p = [Q(1)] + coefficients
    poly = [Q(0)] * (len(p) + 14)
    for j in range(15):
        poly[j] -= Q((-1)**j, factorial(2*j))
        for k, coefficient in enumerate(p):
            poly[j+k] += coefficient * Q((-1)**j, factorial(2*j+1))
    tail = end**15 * (Q(1, factorial(30)) + sum(map(abs, p)) / factorial(31))
    enclose("cot", [v * Q(5, 4) for v in poly], end, tail * Q(5, 4), 51)


def round_to_64(x):
    unit = Q(2) ** (x.numerator.bit_length() - x.denominator.bit_length() - 63)
    return round(x / unit) * unit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true", help="also regenerate all coefficients")
    args = parser.parse_args()
    for script in ("trig/tan_table.py", "trig/atan_table.py", "trig/asin_table.py", "trig/sincosf.py",
                   "trig/sincos_grid.py", "misc/erf.py",
                   "power/small_powers.py", "power/pow_grid.py"):
        subprocess.run([sys.executable, str(HERE / script)] + (["--sollya"] if args.sollya else []),
                       check=True)
    f = coefficients(args.sollya)
    series("asin", f["asin"], Q(1, 4), 56, 38)
    series("sinh", f["sinh"], Q(1), 59, 16)
    for precision in [64, 113]:
        inv = f[f"inv{precision}"]
        series(f"asin {precision}", inv[::2], Q(1, 4), precision+2, 68)
        series(f"atan {precision}", inv[1::2], Q(171573, 1000000), precision+2, 60)
    for lane, name in enumerate(["sinc", "cos"]):
        # 0.049088 > pi/64 + 2^-23. 0.785399 > pi/4.
        series(name, f["sc"][lane::2], Q(49088, 1000000)**2, [69, 73][lane], 10)
        wide = f["wide"][lane::2]
        series(name + " 64", list(map(round_to_64, wide[:11])), Q(785399, 1000000)**2, 65, 15)
        series(name + " 113", wide, Q(785399, 1000000)**2, 114, 20)
    exp2(f["exp2"])
    cot(f["cot"])

    corrupted = f["asin"][:]
    corrupted[0] -= Q(1, 2**53)
    try:
        series("asin negative control", corrupted, Q(1, 4), 56, 38)
    except ArithmeticError:
        print("Rejected changed asin coefficient")
    else:
        raise ArithmeticError("accepted changed asin coefficient")


if __name__ == "__main__":
    main()
