#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Generate and check the table shared by atan and atan2."""
import argparse
from fractions import Fraction as Q
from functools import lru_cache
from math import comb
from pathlib import Path
import re
import subprocess
from tan_table import Bound, EPS, require

HERE = Path(__file__).resolve().parent
LIB = HERE.parents[3] / "include/ccmath/__internal/math/trig"
HEADER = LIB / "atan_table.hpp"
N, DEGREE, DEPTH = 64, 7, 3
COUNT = N*DEPTH + 1


def parse(lines):
    require(lines[0] == ("START", [N, DEGREE, DEPTH]), "generation parameters")
    require(lines[1] == ("PI", [Q(float.fromhex("0x1.921fb54443p0")),
                                -Q(float.fromhex("0x1.73dcb3b399d74p-43"))]), "split pi/2")
    lines = lines[2:]
    length = DEGREE + 2
    require(len(lines) == COUNT*length, "row count")
    for j in range(COUNT):
        cell = lines[j*length:(j+1)*length]
        require([k for k,_ in cell] == ["ROW"] + DEGREE*["VALUE"] + ["EDGE"], "row order")
        p = [x for _, row in cell for x in row]
        require(len(p) == DEGREE+4, "row length")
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

// Regenerate with python3 tools/proofs/math/trig/atan_table.py --generate
namespace ccm::_internal::impl::atan_detail
{
    struct Cell
    {
        double hi;
        double lo;
        double coeff[7];
        double center;
        double linear;
    };

    // clang-format off
    alignas(64) inline constexpr Cell CELLS[] = {
""".replace("    ", "\t")
    for i, p in enumerate(data):
        if i % N == 0:
            result += f"\t\t// 1 + c starts at {2**(i//N)}\n"
        result += ("\t\t{" + words(p[:2]) + ",\n"
                   "\t\t {" + words(p[2:6]) + ",\n"
                   "\t\t  " + words(p[6:9]) + "}, " + words(p[9:]) + "},\n")
    return result + "\t};\n\t// clang-format on\n} // namespace ccm::_internal::impl::atan_detail\n"


def read_data():
    src = HEADER.read_text(encoding="utf8")
    values = [Q(float.fromhex(s)) for s in re.findall(r"-?0x[0-9a-f]+\.[0-9a-f]+p[+-]\d+",src)]
    size = DEGREE+4
    require(len(values)==COUNT*size,"wrong size")
    rows = [values[i:i+size] for i in range(0,len(values),size)]
    require(src==format_table(rows),"invalid table layout or inexact literal")
    return rows


def generated():
    result = subprocess.run(["sollya", "--warnonstderr", "--noprompt", str(HERE / "atan_table.sollya")],
                            check=True, stdout=subprocess.PIPE, text=True)
    rows = [s.split() for s in result.stdout.splitlines()]
    return list(parse([(r[0], [Q(float.fromhex(x)) for x in r[1:]]) for r in rows]))


def alternating(x):
    require(abs(x) <= Q(1, 2), "atan series domain")
    if x < 0:
        return -alternating(-x)
    return sum(((-1)**j)*x**(2*j+1)/(2*j+1) for j in range(96))


QUARTER_PI = 4*alternating(Q(1,5)) - alternating(Q(1,239))
CENTER_ERR = Q(2)**-178


@lru_cache(None)
def angle(c):
    # Rounding once to a dyadic fraction limits the size of the denominators in later operations.
    if c > 2:
        a = 2*QUARTER_PI - alternating(1/c)
    elif c > Q(1, 2):
        a = QUARTER_PI + alternating((c-1)/(c+1))
    else:
        a = alternating(c)
    return Q(round(a*2**180), 2**180)


def uniform(poly, w):
    # The sum of absolute Chebyshev coefficients bounds the polynomial over the whole cell.
    values = [Q(0)]*len(poly)
    for k, x in enumerate(poly):
        v = x*(w/2)**k
        for j in range(k+1):
            values[abs(k-2*j)] += v*comb(k, j)
    return sum(map(abs, values))


def approximation(c, w, high, low, first, coefficients):
    # Use (1 + x^2)atan'(x) = 1 for the recurrence and the expansion of log(1 + i*c + i*z) for the tail.
    degree = 15
    t = [angle(c), 1/(1+c*c)]
    for j in range(1, degree):
        t.append(-(2*c*j*t[j]+(j-1)*t[j-1])/((j+1)*(1+c*c)))
    t[0] -= high + first*c + low
    t[1] -= first
    for j, x in enumerate(coefficients):
        t[j+1] -= x
    q = w / max(1, c)
    tail = q**(degree+1)/((degree+1)*(1-q))
    if not c:
        require(t[0] == 0, "nonzero approximation at zero")
        # Bound the error divided by |x| in the origin cell.
        return uniform(t[1:], w) + tail/w
    return uniform(t, w) + tail + CENTER_ERR


def arithmetic(c, w, low, coefficients):
    # At the first positive center x can fall just below c/2 so Sterbenz no longer applies.
    d = Bound(w, EPS*w if c and 2*w > c else 0)
    terms = [Bound(x) for x in coefficients]
    z = d
    while len(terms)>1:
        terms = [terms[i]+z*terms[i+1] if i+1<len(terms) else terms[i]
                 for i in range(0,len(terms),2)]
        z = z*z
    value = Bound(low) + d*terms[0]
    if not c:
        return value.err/w
    return value.err


def verify(rows):
    require(len(rows)==COUNT, "cell count")
    peak = {}
    for j, p in enumerate(rows):
        h, lo, c, first = p[0], p[1], p[-2], p[-1]
        q, r = divmod(j, N)
        require(c == 2**q*(1+Q(r,N))-1, f"center {j}")
        w = Q(2**q, 2*N) + Q(2)**-47
        require(first == int(c<=Q(5,16)), f"leading multiplier {j}")
        require((h*2**40).denominator == 1 and abs(h)<=2, f"grid {j}")
        require(not first or h==0, f"origin leading term {j}")
        require(abs(h+c*first+lo-angle(c)) <= Q(2)**-59, f"constant {j}")
        for width, degree in [(53,DEGREE),(24,5)]:
            poly = p[2:degree+2]
            err = approximation(c,w,h,lo,first,poly)
            rnd = arithmetic(c,w,lo,poly)
            # The first cell uses a lower bound on atan(x)/x since atan(0) is zero.
            minimum = angle(c-w)-CENTER_ERR if c else Q(99,100)
            for name, bound in (("fit",err), ("arithmetic",rnd), ("sum",err+rnd)):
                key = (width,name)
                peak[key] = max(peak.get(key,(0,0)), (bound/minimum,j))
    for (width,name),(v,j) in peak.items():
        print(width,name,"relative",float(v),"ulps",float(v*2**width),"worst cell",j)
    require(peak[53,"sum"][0] < Q(1,2**55), "binary64 cell evaluation")
    require(peak[24,"sum"][0] < Q(1,2**40), "binary32 cell evaluation")
    return peak


def reduction(rows):
    ph = Q(float.fromhex("0x1.921fb54443p0"))
    pl = -Q(float.fromhex("0x1.73dcb3b399d74p-43"))
    require(abs(ph+pl-2*QUARTER_PI)+CENTER_ERR< Q(2)**-93, "split quadrant")
    require((ph*2**40).denominator == 1, "quadrant grid")
    require(8*EPS < Q(2)**-47, "index rounding")
    # The lower half of the cell narrows when the exponent changes.
    for i, p in enumerate(rows):
        c = p[-2]
        if i+1 < len(rows):
            require(rows[i+1][-2]-c == Q(2**(i//N),N), "cell spacing")
        require(all((x*2**150).denominator == 1 for x in p), "coefficient grid")
        require(max(map(abs, p)) <= 8, "cell range")
    require(rows[-1][-2] == 7 and DEPTH*N == 192, "last cell")
    # The exponent gap keeps the argument at or above 2^-109 even in the first cell.
    first = rows[0][2:9]
    require(first[1::2] == [0,0,0], "origin parity")
    require(-1 < first[0] < -Q(2)**-80 and -1 < first[2] < -Q(1,4)
            and Q(1,8) < first[4] < 1 and -1 < first[6] < -Q(1,16), "origin signs")
    require(7*60+150 < 1022 and 7*109+80 < 1022, "polynomial normal range")
    # Scaling the smaller inputs by 2^512 keeps the product residual above underflow.
    require(-1074+512 >= -900 and 901+105 < 1022, "ratio product range")
    # Since |atan''| < 1, the change in slope is bounded by the change in the argument.
    diff = Q(0)
    for p in rows[:N+1]:
        c = p[-2]
        w = Q(2 if c==1 else 1,2*N) + Q(2)**-47
        diff = max(diff, abs(p[2]+p[-1]-1/(1+c*c)) + w + EPS)
    quotient = EPS*diff + Q(2)**-70
    require(quotient < Q(2)**-57, "quotient correction error per unit ratio")
    print("Maximum error of the local linear quotient correction per unit ratio",float(quotient))


def bind(src):
    def normalize(s):
        return re.sub(r"\s+", "", re.sub(r"//[^\n]*|/\*.*?\*/", "", s, flags=re.S))

    operations = [
        "hi(k*0x1.921fb54443p0),lo(k*(-0x1.73dcb3b399d74p-43))",
        "ROTATE[]={{1,0},{-1,1},{-1,2},{1,1},{-1,0},{1,-1},{1,-2},{-1,-1},};",
        "if(num<0x1p-900){double scale=0x1p512;if(!support::is_constant_evaluated()){"
        "scale=support::fp::rounding_barrier(scale);}num*=scale;den*=scale;}",
        "return support::product_residual(-q,den,num)/den;",
        "word=static_cast<unsigned>(support::fp::FPBits<double>(a+1.0).uintval()>>32);",
        "j=(word-0x3ff00000U+0x2000U)>>14;",
        "cell=CELLS[j];",
        "p=cell.coeff;",
        "z=a-cell.center;",
        "z2=z*z;",
        "z4=z2*z2;",
        "c0=p[0]+z*p[1];",
        "c1=p[2]+z*p[3];",
        "leading=cell.hi+cell.linear*a;",
        "if constexpr(Small)",
        "poly=(c0+z2*c1)+z4*p[4];",
        "value=leading+(cell.lo+z*poly);",
        "return o.full+o.sign*value;",
        "c2=p[4]+z*p[5];",
        "poly=(c0+z2*c1)+z4*(c2+z2*p[6]);",
        "term=o.sign*leading;",
        "head=o.hi+term;",
        "residual=term-(head-o.hi);",
        "tail=cell.lo+(z*poly+correction*(p[0]+cell.linear));",
        "return head+((o.lo+residual)+o.sign*tail);",
        "swap=a>b;",
        "num=swap?b:a;",
        "den=swap?a:b;",
        "num=_mm_cvtsd_f64(_mm_min_sd(_mm_set_sd(a),_mm_set_sd(b)));",
        "den=_mm_cvtsd_f64(_mm_max_sd(_mm_set_sd(a),_mm_set_sd(b)));",
        "ratio=num/den;",
        "rot=ROTATE[(sy<<2)+(sx<<1)+static_cast<unsigned>(swap)];",
        "correction=quotient_tail(num,den,ratio);",
        "evaluate<small>(ratio,rot,correction)",
        "least=Bits(small?T(0x1p-12):T(0x1p-27)).uintval();",
        "m=bits.abs().uintval();",
        "if(CCM_LIKELY(m-least<=Bits(T(7)).uintval()-least))",
        "sign=atan_detail::ROTATE[key].sign;",
        "atan_detail::evaluate<small>(static_cast<double>(Bits::abs_value(x)),atan_detail::Orientation(sign,0))",
        "atan_detail::evaluate<small>(1/a,atan_detail::ROTATE[key+1])",
        "limit=std::numeric_limits<T>::digits+2;",
        "if(gap>limit)",
        "if(gap< -limit&&x_bits.is_neg())",
        "if(CCM_UNLIKELY(gap< -(std::numeric_limits<T>::digits+1)/2&&!x_bits.is_neg()))",
        "return atan_detail::finite_angle(y,x);",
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
    impl = (LIB / "atan_impl.hpp").read_text(encoding="utf8")
    bind(impl)
    for token in ("0x2000U", "0x1p512", "0x1p-900", "rounding_barrier(scale)", "p[5]", "z4", "cell.linear"):
        try:
            bind(impl.replace(token, "INVALID"))
        except ArithmeticError:
            continue
        raise AssertionError("negative control failed for " + token)
    if args.generate:
        HEADER.write_bytes(format_table(data).encode("utf8"))
    if args.sollya or args.generate:
        require(read_data()==data, "Sollya output differs")
        print("Matched",len(data)*(DEGREE+4),"atan table words")


if __name__ == "__main__":
    main()
