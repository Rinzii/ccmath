#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Generate the asin table and bound the error before the final rounding."""
import argparse
from fractions import Fraction as Q
from functools import lru_cache
from math import isqrt
from pathlib import Path
import re
import subprocess
from tan_table import Bound, EPS, require
from atan_table import QUARTER_PI, uniform

HERE = Path(__file__).resolve().parent
LIB = HERE.parents[3] / "include/ccmath/__internal/math/trig"
HEADER = LIB / "asin_table.hpp"
N, DEGREE, DEPTH = 16, 8, 5
COUNT = N*(DEPTH-1)+1
PH = Q(float.fromhex("0x1.921fb54443p0"))
PL = -Q(float.fromhex("0x1.73dcb3b399d74p-43"))
CENTER_ERR = Q(1,2**185)

def parse(lines):
    require(lines[0]==("START", [N, DEGREE, DEPTH]), "generation parameters")
    require(lines[1]==("PI", [PH, PL]), "pi/2 split")
    lines = lines[2:]
    length = DEGREE + 2
    require(len(lines)==COUNT*length, "row count")
    for j in range(COUNT):
        cell = lines[j*length:(j+1)*length]
        require([k for k,_ in cell]==["ROW"]+DEGREE*["VALUE"]+["EDGE"], "row order")
        p = [x for _, row in cell for x in row]
        require(len(p)==DEGREE+3, "row length")
        yield p


def format_table(data):
    def words(xs):
        return ", ".join(float(x).hex() for x in xs)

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

// Regenerate with python3 tools/proofs/math/trig/asin_table.py --generate
namespace ccm::_internal::impl::inv_trig_detail
{
    struct AsinCell
    {
        double hi;
        double lo;
        double coeff[8];
        double center;
    };

    // clang-format off
    alignas(64) inline constexpr AsinCell ASIN_CELLS[] = {
""".replace("    ", "\t")
    for j, p in enumerate(data):
        if j % N == 0:
            result += f"\t\t// 1 - c starts at 2^-{j//N+1}\n"
        result += ("\t\t{" + words(p[:2]) + ",\n"
                   "\t\t {" + words(p[2:6]) + ",\n"
                   "\t\t  " + words(p[6:10]) + "}, " + words(p[10:]) + "},\n")
    return result + "\t};\n\t// clang-format on\n} // namespace ccm::_internal::impl::inv_trig_detail\n"


def read_data():
    src = HEADER.read_text(encoding="utf8")
    values = [Q(float.fromhex(s)) for s in re.findall(r"-?0x[0-9a-f]+\.[0-9a-f]+p[+-]\d+",src)]
    size = DEGREE+3
    require(len(values)==COUNT*size, "wrong size")
    rows = [values[i:i+size] for i in range(0,len(values),size)]
    require(src==format_table(rows), "invalid table layout or inexact literal")
    return rows


def generated():
    result = subprocess.run(["sollya", "--warnonstderr", "--noprompt", str(HERE / "asin_table.sollya")],
                            check=True, stdout=subprocess.PIPE, text=True)
    rows = [s.split() for s in result.stdout.splitlines() if s]
    return list(parse([(r[0], [Q(float.fromhex(x)) for x in r[1:]]) for r in rows]))


def root(v):
    """Lower sqrt bound with absolute error less than 2^-210."""
    return Q(isqrt((v.numerator << 420)//v.denominator), 1 << 210)


@lru_cache(None)
def angle(c):
    # For c > 1/2 the half-angle identity keeps the argument of the series in DLMF 4.24.1 small.
    near = c <= Q(1,2)
    square = c*c if near else (1-c)/2
    require(0 <= square <= Q(1,4), "series domain")
    term = Q(1)
    acc = term
    for j in range(1, 100):
        term *= square * (2*j-1) / (2*j)
        acc += term / (2*j+1)
    v = (c if near else root(square))*acc
    y = v if near else 2*QUARTER_PI-2*v
    return Q(round(y*2**190), 2**190)


def weights(c, count):
    # The equation (1 - x^2)y'' = xy' gives a positive recurrence for the coefficients.
    w = [Q(0), Q(1)]
    for j in range(count-1):
        w.append(((j+1)*(2*j+1)*c*w[-1]+j*j*w[-2]) /
                 ((1-c*c)*(j+2)*(j+1)))
    return w[1:]


def approximation(c, w, high, low, coefficients):
    # The nearest singularity at one limits the radius of the derivative series.
    degree = DEGREE+5
    deriv = root(1/(1-c*c))
    step = Q(1, 2**210)
    rho = w/(1-c)
    require(rho < Q(1,12), "Taylor series radius")
    tail = w*(deriv+step)*rho**degree/((degree+1)*(1-rho))
    shape = weights(c,degree)
    t = [angle(c)-high-low] + [v*deriv for v in shape]
    for j, x in enumerate(coefficients):
        t[j+1] -= x
    error = step*sum(v*w**j for j, v in enumerate(shape,1))
    return uniform(t,w) + tail + error + CENTER_ERR


def arithmetic(w, low, coefficients, cosine):
    # A full ulp per operation also covers directed rounding.
    z = Bound(w)
    poly = estrin(z,coefficients)
    correction = Bound(PL)+Bound(low) if cosine else Bound(low)
    tail = correction+z*poly
    return tail.err + (abs(PH+PL-2*QUARTER_PI) + CENTER_ERR if cosine else 0)


def verify(rows):
    require(len(rows)==COUNT, "cell count")
    require((PH*2**40).denominator==1, "quadrant grid")
    require(abs(PH+PL-2*QUARTER_PI)+CENTER_ERR < Q(2)**-93, "pi/2 split")
    peak = {}
    for j, p in enumerate(rows):
        h, lo, c = p[0], p[1], p[-1]
        e, i = divmod(j+N,N)
        scale = Q(2)**(-e)
        require(c==1-scale*(1-Q(i,2*N)), f"center {j}")
        require((h*2**40).denominator==1 and 0<h<2, f"grid {j}")
        # At a power of two the preceding binade doubles the left radius.
        radius = Q(2 if j and not i else 1, 4*N)
        w = scale*(radius+Q(2)**-19)
        require(2*w<c and c+w<1, "exact reduction")
        coeff = p[2:-1]
        err = approximation(c,w,h,lo,coeff)
        for cosine in (False,True):
            name = "acos" if cosine else "asin"
            # asin(t)>=t and acos(t)>=sqrt(2*(1-t)) for 0<=t<=1.
            minimum = root(2*(1-c-w)) if cosine else c-w
            require(minimum>0,"lower bound")
            rnd = arithmetic(w,lo,coeff,cosine)
            for stage, v in (("fit",err), ("arithmetic",rnd), ("sum",err+rnd)):
                key = name,stage
                peak[key] = max(peak.get(key,(0,0)), (v/minimum,j))
    for (name, stage), (v, j) in peak.items():
        print(name,stage,"relative",float(v),"ulps",float(v*2**53),"worst cell",j)
    for name in ("asin","acos"):
        require(peak[name,"sum"][0]*2**53 < Q(1,5), "cell evaluation")
    return peak

def distance(word):
    """Decode a positive normal binary64 value with low word zero."""
    e, m = divmod(word, 2**20)
    require(0<e<2047, "distance range")
    return Q(2)**(e-1023) * (1+Q(m,2**20))


def reduction(rows):
    # The index discards the low word so each row also has to cover those bits.
    first, last = 0x3fe00000, 0x3ff00000-(DEPTH<<20)
    step = (1<<20)//N
    require(distance(first)==Q(1,2) and distance(last)==Q(2)**-DEPTH, "index range")
    require((first+step//2-last)//step==COUNT-1, "last index")
    for j, p in enumerate(rows):
        e, i = divmod(j+N,N)
        c = p[-1]
        mid = first-step*j
        require(distance(mid)==1-c, "word at center")
        lower = distance(max(last, mid-step//2+1))
        upper = distance(min(first, mid+step//2+1))
        w = (Q(2 if j and not i else 1,4*N)+Q(2)**-19)*Q(2)**-e
        require(1-c-w <= lower <= 1-c <= upper <= 1-c+w, "cell width")
        require(all((x*2**200).denominator==1 for x in p), "coefficient grid")
        require(max(map(abs,p)) < 2**60, "coefficient range")
    # Every nonzero z is a multiple of 2^-53 so its powers stay normal.
    require(200+53*DEGREE < 1022 and 60+DEGREE < 1023, "intermediate range")
    print("Proved index bounds and arithmetic range for", COUNT, "cells")


def estrin(z, coefficients):
    terms = [Bound(x) for x in coefficients]
    while len(terms) > 1:
        terms = [terms[i] + z*terms[i+1] if i+1 < len(terms) else terms[i]
                 for i in range(0, len(terms), 2)]
        z = z*z
    return terms[0]


def inner_bound(p, end):
    # The square is exact for binary32 inputs widened to binary64.
    z = Bound(end*end, EPS*end*end)
    tail = (Bound(end)*z)*estrin(z,p)
    err = tail.err + end*Q(2)**-56
    # The first two subtractions in acos are exact on their respective grids.
    lo = end*Q(2)**-25
    corr = Bound(PL)+(Bound(lo)+tail)
    ac_err = err + corr.err-tail.err + abs(PH+PL-2*QUARTER_PI) + CENTER_ERR
    return err/end, ac_err  # acos(x)>1 everywhere in [-1/2,1/2]


def end_bound(p, depth):
    # Keeping 26 bits of the root makes h*h and u - h*h exact.
    b = Q(2)**(-((depth+1)//2))
    require(b*b >= Q(2)**(-depth-1), 'root bound')
    head_err = Q(2)**-25 + EPS
    delta_err = ((1+EPS)/(1-3*EPS)-1)*head_err
    z = Bound(b*b)
    tail = (Bound(b,b*EPS)*z)*estrin(z,p)
    low = Bound(b*head_err,b*delta_err) + tail
    # Only acos near +1 can approach zero here.
    fit = b*Q(2)**-56
    quadrant = abs(PH+PL-2*QUARTER_PI) + CENTER_ERR
    return ((low.err+fit)/b,
            2*((Bound(PL)+low).err+fit+quadrant),
            (Bound(PL)+Bound(2*low.mag,2*low.err)).err+2*fit+quadrant)

def other_ranges():
    import sys
    sys.path.insert(0, str(HERE.parent))
    from check_coefficients import array, series
    p = array(LIB/"inv_trig_data.hpp", "k_asin_coeffs", 13)
    f = array(LIB/"inv_trig_data.hpp", "k_asinf_coeffs", 11)
    series("asin", p, Q(1,4), 56, 38)
    series("asinf", f, Q(1,4), 50, 38)
    for a in (p,f):
        require(max(map(abs,a)) < 1, "coefficient range")
        # The negative coefficient shares a group with a larger positive constant.
        for j in range(0,len(a),2):
            lo = a[j] + (min(0,a[j+1])/4 if j+1<len(a) else 0)
            require(lo > Q(2)**-20 and abs(a[j]) < 1, "positive pair")
    require(54*12+27*3+20<1022, "polynomial intermediate range")
    # Keeping 26 bits places h on a grid no finer than 2^-52.
    require(27+25==52 and 26*2<=53, "head precision")
    require(PH-Q(1,2)>1 and PH+Q(1,4)<2, "head range")
    central = inner_bound(p,Q(1,2))
    outer = end_bound(p,DEPTH)
    require(max(central)*2**53<Q(5,6), "central error")
    require(max(outer)*2**53<Q(1,5), "half angle error")
    print("Central, endpoint maximum pre-rounding ulps",
          float(max(central)*2**53),float(max(outer)*2**53))
    # For binary32 inputs both the square and the half-angle reduction are exact in binary64.
    b = Q(1,2)
    r = Bound(b,b*EPS)
    z = Bound(b*b)
    arc = r+(r*z)*estrin(z,f)
    per_r = arc.err/b+Q(2)**-50
    pi = Q(float.fromhex("0x1.921fb54442d18p0"))
    quadrant = 2*(abs(pi-2*QUARTER_PI)+CENTER_ERR)
    shifted = 2*(per_r+quadrant+4*EPS)
    require(shifted < Q(2)**-46, "binary32 error before conversion")
    print("Binary32 relative error before conversion",float(shifted))


def bind(src):
    def normalize(s):
        return re.sub(r"\s+", "", re.sub(r"//[^\n]*|/\*.*?\*/", "", s, flags=re.S))

    operations = [
        "ASIN_PI_HI = 0x1.921fb54443p0;",
        "ASIN_PI_LO = -0x1.73dcb3b399d74p-43;",
        "SIGNS[] = {1.0, -1.0};",
        "z2 = z*z; const double z4 = z2*z2; const double z8 = z4*z4;",
        "a = (p[0]+z*p[1]) + z2*(p[2]+z*p[3]);",
        "b = (p[4]+z*p[5]) + z2*(p[6]+z*p[7]);",
        "c = p[8]+z*p[9];",
        "if constexpr (N == 11) return (a+z4*b) + z8*(c+z2*p[10]);",
        "else return (a+z4*b) + z8*((c+z2*(p[10]+z*p[11]))+z4*p[12]);",
        "return Bits(static_cast<std::uint64_t>(Bits(x).uintval() & 0xfffffffff8000000ULL)).get_val();",
        "word = static_cast<unsigned>(support::fp::FPBits<double>(1.0-a).uintval()>>32);",
        "j = (0x3fe08000U-word)>>16;",
        "cell = ASIN_CELLS[j];",
        "p = cell.coeff;",
        "z = a-cell.center;",
        "z2 = z*z; const double z4 = z2*z2;",
        "low = (p[0]+z*p[1]) + z2*(p[2]+z*p[3]);",
        "high = (p[4]+z*p[5]) + z2*(p[6]+z*p[7]);",
        "poly = low+z4*high;",
        "if constexpr (Cosine) return (ASIN_PI_HI-sign*cell.hi)+((ASIN_PI_LO-sign*cell.lo)-(sign*z)*poly);",
        "else return sign*cell.hi+(sign*cell.lo+(sign*z)*poly);",
        "z = outer ? (1.0-a)*0.5 : a*a;",
        "r = outer ? (support::is_constant_evaluated() ? gen::sqrt_gen(z) : rt::sqrt_unchecked(z)) : a;",
        "poly = asin_poly(z,inv_trig_data::k_asinf_coeffs);",
        "arc = r+(r*z)*poly;",
        "half_pi = 0x1.921fb54442d18p0;",
        "sign = SIGNS[neg];",
        "return static_cast<float>(outer ? (neg ? 2*half_pi-2*arc : 2*arc) : half_pi-sign*arc);",
        "return static_cast<float>(sign*(outer ? half_pi-2*arc : arc));",
        "u = (1.0-a)*0.5;",
        "r = support::is_constant_evaluated() ? gen::sqrt_gen(u) : rt::sqrt_unchecked(u);",
        "h = asin_head(r);",
        "delta = (u-h*h)/(r+h);",
        "tail = delta+(r*u)*asin_poly(u,inv_trig_data::k_asin_coeffs);",
        "return neg ? 2*((ASIN_PI_HI-h)+(ASIN_PI_LO-tail)) : 2*(h+tail);",
        "head = ASIN_PI_HI-2*h;",
        "rest = ASIN_PI_LO-2*tail;",
        "return neg ? -head-rest : head+rest;",
        "ax = bits.abs().uintval();",
        "lower = Bits(T(digits==24 ? 0x1p-12 : 0x1p-27)).uintval();",
        "if (ax < lower)",
        "return static_cast<T>(hi+(lo-static_cast<Eval>(x)));",
        "return support::fp::round_with_small_correction(x,bits.sign());",
        "half = Bits(T(0.5)).uintval();",
        "if (CCM_LIKELY(ax<Bits(T(1)).uintval()))",
        "return asin_float<Cosine>(Bits::abs_value(x), ax>half, static_cast<unsigned>(bits.uintval()>>31));",
        "if (CCM_LIKELY(ax<=Bits(T(0x1.fp-1)).uintval()))",
        "if (ax<=half)",
        "v = static_cast<double>(x);",
        "z = v*v;",
        "tail = (v*z)*asin_poly(z,inv_trig_data::k_asin_coeffs);",
        "h=asin_head(v);",
        "return (ASIN_PI_HI-h)+(ASIN_PI_LO-((v-h)+tail));",
        "return v+tail;",
        "return asin_cell<Cosine>(static_cast<double>(Bits::abs_value(x)),SIGNS[bits.uintval()>>63]);",
        "if (CCM_UNLIKELY(bits.is_nan()))",
        "if (CCM_UNLIKELY(bits.abs().uintval()>Bits(T(1)).uintval()))",
        "if (CCM_UNLIKELY(bits.abs().uintval()==Bits(T(1)).uintval()))",
        "if constexpr (digits<=53)",
        "return static_cast<T>(asin_endpoint<Cosine>(static_cast<double>(a),bits.is_neg()));",
    ]
    body = normalize(src)
    for op in operations:
        pos = body.find(normalize(op))
        require(pos >= 0, "missing operation " + op)
        body = body[pos+len(normalize(op)):]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true", help="refit with Sollya 8")
    parser.add_argument("--generate", action="store_true", help="write the generated header")
    args = parser.parse_args()
    data = generated() if args.sollya or args.generate else read_data()
    verify(data)
    reduction(data)
    other_ranges()
    src = (LIB/"inv_trig_impl.hpp").read_text(encoding="utf8")
    bind(src)
    for token in ("0x3fe08000U", "0x1.fp-1", "p[12]", "r+h", "delta", "cell.lo", "ax>half", "ax<lower", "0x1p-27"):
        try:
            bind(re.sub(r"[ \t]+", "", src).replace(token, "INVALID"))
        except ArithmeticError:
            continue
        raise AssertionError("negative control failed for " + token)
    if args.generate:
        HEADER.write_bytes(format_table(data).encode("utf8"))
    if args.sollya or args.generate:
        require(read_data()==data, "Sollya output differs")
        print("Matched",len(data)*(DEGREE+3),"asin table words")


if __name__ == "__main__":
    main()
