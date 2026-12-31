#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Check the binary32 reduction and evaluation before conversion to float."""
import argparse
from fractions import Fraction as Q
from tan_table import Bound, EPS, require
from atan_table import QUARTER_PI

from check_coefficients import array, check, value, series
from proof_sources import regenerate, sources
from check_reduction import min_residue, binary64
from cpp_circuit import Circuit
from cpp_source import parse, scalar

DATA = sources.header("sincos_double_data.hpp")
SOURCE = sources.header("sincos_double_impl.hpp")
PI = 4*QUARTER_PI
RADIUS = Q(2)**-390

# Remainders after 96 terms of the two alternating arctangents.
require((16*Q(1,5)**193+4*Q(1,239)**193)/193 < RADIUS, "Machin enclosure")


def table():
    # The angle error also bounds the error in its sine since |cos(x)| <= 1.
    from math import factorial
    words = array(DATA,"quadrant",34)
    require(all(binary64(v) for v in words), "exact table literals")

    for j in range(17):
        a,b = words[2*j:2*j+2]

        if j == 0 or j == 16:
            require(a == j//16 and b == 0, "table endpoint")
            continue

        x = Q(int(PI*j*2**195), 2**200)
        y = sum((-1)**k*x**(2*k+1)/factorial(2*k+1) for k in range(27))
        error = RADIUS+Q(2)**-200+x**55/factorial(55)
        require(abs(y-a)+error <= abs(a)*EPS/2, "table high part")
        require(abs(y-a-b)+error <= abs(b)*EPS/2, "table residual")

    Circuit(DATA).require("Table", [
        "for (unsigned k=0; k<16; ++k) {"
        "const double s=quadrant[k][0]; const double c=quadrant[16-k][0];"
        "const double ds=quadrant[k][1]; const double dc=quadrant[16-k][1];"
        "values[k]={s,c,ds,dc}; values[k+16]={c,-s,dc,-ds};"
        "values[k+32]={-s,-c,-ds,-dc}; values[k+48]={-c,s,-dc,ds}; }",
    ])
    print("Enclosed 17 split sines and checked all quarter turns")

    return words


def separation():
    # Multiplying by a power of two preserves the relative spacing of the binary32 inputs.
    q = int(PI*2**120)
    require(q < (PI-Q(2)**-390)*2**120 <
            (PI+Q(2)**-390)*2**120 < q+1,"pi endpoints")
    last = (2**23*2**120)//q+1
    require(last*(q+1) < 2**(120+24), "largest multiple")
    closest = Q(1)

    for e in range(1,24):
        top = 2**(121+e)
        step = top >> 24
        limit = min(last,top//q)

        # Including smaller k lets us use a single Farey bracket per binade.
        gap,_ = min_residue(q % step,step,limit)
        rel = Q(gap-limit,min(top,limit*(q+1)))
        closest=min(closest,rel)

    print("Minimum relative separation through k=",last, "at least",float(closest))

    return closest


def reduction(n):
    require(n == 32, "reduction grid")
    a,b,c = array(DATA,"MPI",3)
    inverse = value(scalar(parse(DATA), "EIGHT_OVER_PI"))
    hi = -a*8/n
    lo = -Q(float(b+c))*8/n
    inv = inverse*n/8
    require(all(binary64(v) for v in (hi,lo,inv)), "range reduction constants")
    step = PI/n
    max_x = 2**18

    # Allow either integer at a tie and one extra rounding on x87.
    product = max_x*inv
    delta = max_x*max(abs(inv-n/p) for p in (PI-RADIUS,PI+RADIUS))
    delta += product*((1+EPS)**2-1)
    require(delta < Q(2)**-28 and product*(1+EPS)**2+1 < 2**22, "index")
    require(((max_x*n)/(PI-RADIUS)+Q(1,2)+delta)<2670178, "maximum k")

    gap = separation()
    require(gap>Q(2)**-48, "binary32 input too near a multiple")

    # The high product and x share the 2^-36 grid so their difference below one is exact.
    num = hi.numerator
    require((num//(num&-num)).bit_length()<=31 and (hi*2**36).denominator==1,
            "high word")
    radius = (Q(1,2)+delta)*(step+RADIUS)
    require(radius+2670177*(abs(step-hi)+RADIUS)<1,"exact subtraction")

    # The low coefficient can round twice if the compiler first evaluates it at higher precision.
    factor = (abs(step-hi-lo)+RADIUS+2*EPS*abs(lo))/(step-RADIUS)
    relative = EPS+(1+EPS)*factor/gap
    require(Q(2)**-50 < relative < Q(2)**-37,"relative argument error")
    R = Q((step*2**89).__ceil__(),2**90)+Q(2)**-23
    require(radius*(1+relative)<R, "fit interval")
    require((step-RADIUS)*gap*(1-relative)>Q(2)**-52 and R<Q(1,5), "nonzero argument range")

    # check_reduction.py bounds the leading error of the large reduction by 2^-50.
    require((step-RADIUS)*Q(2)**-31*(1-Q(2)**-50)>Q(2)**-52, "large normal range")
    print("Binary32 relative error in two-part reduction",float(relative))

    return R,relative


def evaluate(n,coeff,bits):
    r,red = reduction(n)
    s,c = (list(col) for col in zip(*coeff))
    series("sincf",s,r*r,bits[0],14)
    series("cosf",c,r*r,bits[1],14)
    require(len(s)==len(c)==2, "reduced degree")

    for p in (s,c):
        require(all(Q(2)**-14<abs(v)<=1 for v in p), "coefficient range")

    require(r*r<Q(1,25) and 2*52*len(s)+54+14<1022, "polynomial intermediates")
    z = Bound(r)*Bound(r)

    def horner(a):
        q = Bound(a[-1])

        for v in reversed(a[:-1]):
            q = Bound(v)+z*q

        return q

    sp,cp = horner(s),horner(c)
    fit_s,fit_c = (Q(2)**-b for b in bits)
    bounds=[]

    for zero in (True,False):
        if zero:
            # Express the computation in units of |rounded r|.
            a = Bound(0)
            br = Bound(1)
            fit = fit_s
            shift = red/(1-red)
            lower = (1-r*r/6)/(1+red)
        else:
            # The same cotangent bound applies to cosine after a quarter turn.
            w = (PI-RADIUS)/n
            ratio = 1/w
            a = Bound(1,EPS)
            br = Bound(ratio,EPS*ratio)*Bound(r)
            fit = fit_c+ratio*r*fit_s
            shift = red*r/(w-w**3/6)
            lower = 1-r*r/2-ratio*r

        # Contraction can only remove a charge within this tree.
        e = (a+(br+z*(a*cp+br*sp))).err
        require(lower>Q(2,5), "lower bound for quadrant result")
        bounds.append((e+fit+shift)/lower)

    answer=max(bounds)
    print("Binary32 maximum relative error before conversion",float(answer))
    require(answer<Q(2)**-37, "binary32 evaluation")


def direct(coeff):
    # The square of a binary32 argument in this range is exact in binary64.
    r = Q(1,2)
    z = Bound(r*r)

    for lane, (name, bits) in enumerate((("sincf",44),("cosf",40))):
        p = [a[lane] for a in coeff]
        require(len(p)==4 and all(Q(2)**-24 < abs(x) <= 1 for x in p), "direct degree")
        series(name,p,r*r,bits,17)
        a,b,c,d = map(Bound,p)
        v = (a+z*b)+(z*z)*(c+z*d)

        # Normalize the sine error by |x| just as for the fit.
        answer = Bound(1)+(Bound(1)*z)*v if lane==0 else Bound(1)+z*v
        err = answer.err+Q(2)**-bits
        lower = 1-r*r/(6 if lane==0 else 2)
        require(err/lower<Q(2)**-39, "direct evaluation")
        print("Direct", name, "relative error before conversion",float(err/lower))


def pairs(name, count):
    p = array(DATA,name,2*count)
    require(all(binary64(c) for c in p), "coefficients must be exact binary64")

    return list(zip(p[:count],p[count:]))


def verify(sollya):
    table()
    reduced = pairs("SINCOSF_REDUCED",2)
    small = pairs("SINCOSF_SMALL",4)

    if sollya:
        rows = regenerate("sincosf.sollya")

        for n,d,data in ((32,2,reduced),(1,4,small)):
            actual = [(value(r[3]),value(r[4])) for r in rows
                      if r[0]=="PAIR" and (value(r[1]),value(r[2]))==(n,d)]
            check(f"binary32 n={n} degree={d}", [x for pair in data for x in pair],
                  [x for pair in actual for x in pair])

    direct(small)
    evaluate(32,reduced,(43,40))


def check_tiny(circuit):
    circuit.require("sincos_eval", [
        "constexpr T tiny = digits <= 24 ? 0x1p-13F : (digits <= 53 ? 0x1p-27F : "
        "(digits <= 64 ? 0x1p-33F : 0x1p-58F));",
    ])


def check_source():
    circuit = Circuit(SOURCE)
    check_tiny(circuit)
    circuit.require("sincos_index", [
        "return rt::ScalarMath<T>::roundeven(scaled);",
        "return support::fp::nearest_integer_with_offset(scaled,T{0x1.8p52});",
    ])
    circuit.require("table_float", [
        "p = data::SINCOS.values[(k + (IsSin ? 0U : 16U)) & 63U];const double z=r*r;"
        " const auto & c=data::SINCOSF_REDUCED;const double sp=c[0][0]+z*c[0][1];"
        " const double cp=c[1][0]+z*c[1][1];const double br=p.cos_hi*r;"
        "return static_cast<float>(p.sin_hi+(br+z*(p.sin_hi*cp+br*sp)));",
    ])
    circuit.require("sincos_eval", [
        "mag = bits.abs().uintval();",
        "if constexpr (cpp::is_same_v<T,float>) {constexpr auto first=Bits(tiny).uintval()+1U;"
        "if (mag-first < Bits(0.5f).uintval()-Bits(tiny).uintval()) {const double a=x;"
        " const double z=a*a;const auto & c=data::SINCOSF_SMALL[IsSin?0:1];"
        "const double p=(c[0]+z*c[1])+(z*z)*(c[2]+z*c[3]);"
        "if constexpr(IsSin) return static_cast<float>(a+(a*z)*p);"
        "else return static_cast<float>(1.0+z*p);"
        " }if(CCM_LIKELY(mag-(Bits(0.5f).uintval()+1U)<Bits(8.f).uintval()-Bits(0.5f).uintval())){const "
        "float shifted=support::fp::narrow_eval(x+0x1.81008p+11f);"
        "const auto key=(Bits(shifted).uintval()>>7)&1023U;const auto &entry=data::GRID.values[key];"
        "const double r=static_cast<double>(x)-data::GRID.center[key];"
        "const double a=IsSin?entry.sin_hi+entry.sin_lo:entry.cos_hi+entry.cos_lo;"
        "const double b=IsSin?entry.cos_hi:-entry.sin_hi;const double z=r*r; const double br=b*r;"
        "const auto &c=data::SINCOSF_REDUCED;const double sp=support::multiply_add(z,c[0][1],c[0][0]);"
        "const double cp=support::multiply_add(z,c[1][1],c[1][0]);"
        "const double p=support::multiply_add(br,sp,a*cp);"
        "return static_cast<float>(support::multiply_add(z,p,a+br));"
        " }if (CCM_LIKELY(mag-first < Bits(0x1p18f).uintval()-first)) {constexpr double "
        "hi=data::MPI[0]*0.25;constexpr double lo=(data::MPI[1]+data::MPI[2])*0.25;const double v=x;"
        " const double k=sincos_index(v*(data::EIGHT_OVER_PI*4.0));"
        "const auto index=static_cast<unsigned>(static_cast<int>(k));const double r=(v+k*hi)+k*lo;"
        " return table_float<IsSin>(index,r); } }",
        "if (CCM_UNLIKELY(mag <= Bits(tiny).uintval()))",
        "if constexpr(cpp::is_same_v<T,float>) { if (!bits.is_finite())return "
        "support::fp::trig_nonfinite_result<T>(x); double r{};"
        "const auto k=sincos_ph::payne_hanek_reduce<32>(x,r); return table_float<IsSin>(k,r); }",
    ])

    for before, after in (
        ("0x1p-13F", "0x1p-12F"),
        ("0.5f", "0.25f"),
        ("0x1p18f", "0x1p19f"),
        ("0.25", "0.5"),
        ("c[0][1]", "c[1][0]"),
        ("16U", "15U"),
        ("k*lo", "k*hi"),
        ("c[3]", "c[2]"),
        ("a*z", "a+z"),
        ("0x1.81008p+11f", "0x1.8101p+11f"),
        ("Bits(shifted).uintval() >> 7", "Bits(shifted).uintval() >> 6"),
        ("1023U", "511U"),
        ("entry.cos_lo", "entry.cos_hi"),
        ("a+br", "a-br"),
    ):
        circuit.reject(before, after)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true", help="refit both intervals with Sollya 8")
    args = parser.parse_args()
    verify(args.sollya)
    check_source()


if __name__ == "__main__":
    main()
