#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Generate the erf and erfc tables and check their approximation error."""
import argparse
from fractions import Fraction as Q
from functools import lru_cache
from math import comb, factorial, isqrt
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"trig"))
from tan_table import Bound, EPS, product, require
from atan_table import QUARTER_PI, uniform
from asin_table import estrin
from cpp_source import initializer, numbers, numeric_rows, parse as cpp_parse, value as number
from cpp_circuit import Circuit
from proof_sources import generation, sollya, sources

HEADER = sources.generated_header("erf_data.hpp", "erf_impl.hpp")
SIZES = {"BASE": (1, 2), "CENTRAL6": (1, 7), "CENTRAL11": (1, 12),
         "TAIL16": (1, 16), "CELL": (84, 15), "WIDE": (56, 4), "EXP": (32, 2),
         "TAIL20": (1, 20), "TAIL44": (1, 44), "LN":(1,1), "EXP_WIDE": (1,32)}


def exponent(v):
    a, b = abs(v).as_integer_ratio()
    e = a.bit_length()-b.bit_length()

    return e-int(a < b*Q(2)**e)


def word(v, wide=False):
    p = 113 if wide else 53
    e = exponent(v)
    m = abs(v)*Q(2)**(p-1-e)
    require(m.denominator == 1 and 2**(p-1) <= m < 2**p, "not exactly representable")
    tail = format(int(m), "x")[1:].rstrip("0") or "0"

    return ("-" if v<0 else "") + f"0x1.{tail}p{e:+d}" + ("L" if wide else "")


def rows(words):
    result = {}

    for key, (n, k) in SIZES.items():
        require(len(words[key]) == n*k, "word count for "+key)
        result[key] = [words[key][j:j+k] for j in range(0,n*k,k)]

    return result


def generated():
    return parse(sollya("erf.sollya"))


def parse(text):
    values = {k:[] for k in SIZES}

    for line in text.splitlines():
        fields = line.split()

        if not fields or fields[0] not in ("BASE","CENTRAL","CELL","TERM","WIDE","TAIL","EXP","LN","EXP_WIDE"):
            continue

        key = fields[0]
        a = [number(x) for x in fields[1:]]

        if key in ("CENTRAL","TAIL"):
            key += str(int(a.pop(0)))

        if key == "TERM":
            key = "CELL"

        if key in values:
            values[key].extend(a)

    return rows(values)


def generated_files():
    t = generated()

    def group(values, wide=False):
        return ", ".join(word(x, wide) for x in values)

    def series(key, wide=False):
        values = t[key][0]
        width = 3 if wide else 4

        return "\n".join("\t\t" + group(values[i:i + width], wide) + ","
                         for i in range(0, len(values), width))

    cells = []
    steps = {0: 8, 4: 16, 20: 32}

    for index, row in enumerate(t["CELL"]):
        if index in steps:
            cells.append(f"\t\t// Step 1/{steps[index]}")

        cells.extend((
            "\t\t{" + group(row[:3]) + ",",
            "\t\t {" + group(row[3:7]) + ",",
            "\t\t  " + group(row[7:11]) + ",",
            "\t\t  " + group(row[11:]) + "}},",
        ))

    anchors = ("\t\t{" + group(row[:2], True) + ",\n\t\t " + group(row[2:], True) + "}," for row in t["WIDE"])
    scales = ("\t\t{" + group(row) + "}," for row in t["EXP"])
    g, m = t["BASE"][0]

    return {HEADER: generation.render_table(
        HEADER, __file__, base=word(g, True), base_minus_one=word(m, True),
        central_float=series("CENTRAL6"), central_double=series("CENTRAL11"), tail=series("TAIL16"),
        cells="\n".join(cells), anchors="\n".join(anchors), scales="\n".join(scales),
        tail64=series("TAIL20", True), tail113=series("TAIL44", True),
        ln2_over_32_lo=word(t["LN"][0][0], True), scale_lo=series("EXP_WIDE", True),
    )}


def read_data():
    root = cpp_parse(HEADER)

    def constants(name):
        return [number(s) for s in numbers(initializer(root, name))]

    require(constants("OFFSETS") == [0, 4, 20], "wrong section offsets")
    words = {
        "BASE": constants("TWO_OVER_ROOT_PI") + constants("TWO_OVER_ROOT_PI_MINUS_ONE"),
        "CENTRAL6": constants("CENTRAL_F"),
        "CENTRAL11": constants("CENTRAL_D"),
        "TAIL16": constants("TAIL"),
        "TAIL20": constants("TAIL_64"),
        "TAIL44": constants("TAIL_113"),
        "LN": constants("LN2_OVER_32_LO"),
        "EXP_WIDE": constants("SCALE_LO"),
    }

    for key, name, record, fields, element in (
        ("CELL", "CELLS", "Cell", ("center", "hi", "lo", ("coeff", 12)), "double"),
        ("WIDE", "WIDE", "Anchor", ("center", "hi", "lo", "derivative"), "long double"),
        ("EXP", "SCALES", "Scale", ("hi", "lo"), "double"),
    ):
        data = numeric_rows(root, name, record, SIZES[key][0], fields, element)
        words[key] = [x for row in data for x in row]

    return rows(words)


# Machin's identity gives the enclosure for pi without a floating-point conversion.
GRID = 2**256
G = Q(isqrt((GRID**2 * QUARTER_PI.denominator)//QUARTER_PI.numerator), GRID)
RADIUS = Q(2)**-212
require(G**2*(QUARTER_PI+Q(2)**-402) < 1 <
        (G+Q(2,GRID))**2*(QUARTER_PI-Q(2)**-402), "2/sqrt(pi)")


@lru_cache(None)
def anchor(c):
    # Evaluating DLMF 7.6.1 with rationals avoids cancellation at larger centers.
    require(0 <= c <= 4, "anchor domain")
    n = 166
    require(Q(16**n,factorial(n))<Q(2)**-256, "alternating tails")
    k = -c*c
    e = s = Q(0)

    for j in range(n,0,-1):
        e = 1+k*e/j
        s = Q(1,2*j-1)+k*s/j

    def dyadic(x):
        return Q(round(x*GRID), GRID)

    return dyadic(1-c*G*s),dyadic(G*e)


def expansion(c, w, degree):
    center, g = anchor(c)
    r = [Q(0), Q(1)]

    for j in range(1,degree):
        r.append(2*(c*j*r[j]-(j-1)*r[j-1])/(j*(j+1)))

    # The recurrence bounds each pair of omitted terms by a geometric series.
    q = 2*w*(c+w)/(degree+1)
    require(q < Q(1, 10), "pair ratio")
    a = [abs(r[j])*w**j for j in range(1,len(r))]
    rem = 2*max(a[-2:])*q/(1-q)
    tail = RADIUS + RADIUS*sum(a) + (g+RADIUS)*rem
    lower = center - g*sum(a) - tail
    require(lower>0, "cell positivity")

    return [center]+[x*g for x in r[1:]],tail,lower


def center_rows(t):
    err = [0,0]
    eval_err = [0,0]

    for index, (c,h,l,*a) in enumerate(t["CELL"]):
        section = int(index>=4)+int(index>=20)
        j = index-[0,4,20][section]
        w = Q(2)**(-4-section)
        n = 4*4**section
        require(0<=j<n and c==Q(2)**(section-1)+(2*j+1)*w, "midpoint")
        require(n == 1 << (20-(18-2*section)), "cell address")

        # The center and |x| share a binade so the subtraction is exact.
        exact, rem, lower = expansion(c,w,23)
        require(abs(h+l-exact[0]) < Q(2)**-104*exact[0]+RADIUS,
                "center words")
        require(all(Q(2)**-90<abs(x)<16 for x in a), "term range")

        for k,n in enumerate([8,12]):
            diff = exact[:]

            for i, coeff in enumerate([h+l]+a[:n]):
                diff[i] -= coeff

            fit = uniform(diff,w)+rem
            low = Bound(l)+Bound(w)*estrin(Bound(w),a[:n])
            err[k] = max(err[k], fit/lower)
            eval_err[k] = max(eval_err[k], (fit+low.err)/lower)

    # Even after cancellation the grid spacing is at least 2^(-142 - 12*53).
    require(142+12*53<1022, "smallest intermediate")
    print("Cell relative approximation and evaluation bounds",list(map(float,err)),list(map(float,eval_err)))

    for p, v in zip((36,55),err):
        require(v < Q(2)**-p, "cell fit")

    for p, v in zip((36,49),eval_err):
        require(v < Q(2)**-p, "cell evaluation")

    for k,(c,h,l,g) in enumerate(t["WIDE"]):
        require(c==Q(8*k+69,128), "wide center")
        a,b = anchor(c)
        require(abs(h+l-a)<=a*Q(2)**-157+RADIUS and abs(g-b)<=b*Q(2)**-112+RADIUS,"wide values")

        for n,bits in ((14,68),(22,117)):
            exact,tail,floor = expansion(c,Q(5,128),n+5)
            require(sum(abs(x)*Q(5,128)**i for i,x in enumerate(exact) if i>n)+tail <
                    Q(2)**-bits*floor,"wide fit")



def sum_poly(a,b):
    return [(a[k] if k<len(a) else 0)+(b[k] if k<len(b) else 0)
            for k in range(max(len(a),len(b)))]


def convergent(n):
    # DLMF 7.9.1 gives alternating bounds for the scaled tail with t = 1/x^2.
    a,b = [Q(1)],[Q(1)]

    for j in range(n,0,-1):
        a,b = b,sum_poly(b,[0]+[x*j/2 for x in a])

    require(all(x>0 for x in b), "positive denominator")

    return a,b


def positive(coeff, depth=0):
    if min(coeff)>0:
        return

    require(depth < 10 and min(coeff[0],coeff[-1])>0, "Bernstein positivity")
    left,right = [coeff[0]],[coeff[-1]]

    while len(coeff)>1:
        coeff = [(a+b)/2 for a,b in zip(coeff,coeff[1:])]
        left.append(coeff[0])
        right.append(coeff[-1])

    positive(left, depth+1)
    positive(right[::-1], depth+1)


def bounded(diff,den,end,error):
    # Positive Bernstein coefficients for error*den +/- diff bound the quotient on the whole interval.
    for s in (-1,1):
        p = sum_poly([s*x for x in diff],[error*x for x in den])
        deg = len(p)-1
        b = [x*end**j/comb(deg,j) for j,x in enumerate(p)]
        positive([sum(b[j]*comb(k,j) for j in range(k+1)) for k in range(deg+1)])


def tail(t):
    p = [1]+t["TAIL16"][0]
    end = Q(1,16)
    fit = Q(2)**-61

    for n in [35,36]:
        a,b = convergent(n)
        diff = sum_poly(product(p,b),[-x for x in a])
        bounded(diff,b,end,fit)

    print("Binary64 tail fit < 2^-61")

    for m,order,bits,digits in ((20,48,72,64),(44,104,120,113)):
        coeff = t[f"TAIL{m}"][0]

        for n in (order-1,order):
            a,b = convergent(n)
            diff = sum_poly(product([1]+coeff,b),[-x for x in a])
            bounded(diff,b,end,Q(2)**-bits)

        # Each power of t also carries the rounding error in t itself.
        u = Q(2)**(1-digits)
        total = Q(0)

        for j,y in enumerate(coeff,1):
            factor = (1+u)**(3*j+1)/(1-u)**j-1
            total += abs(y)*end**j*factor

        require(total+Q(2)**-bits<u/4,"wide tail polynomial evaluation")
        print("Extended tail fit < 2^-"+str(bits), "including evaluation",float(total+Q(2)**-bits))

    # The error in t includes rounding the square before taking its reciprocal.
    arg = Bound(end, end*2*EPS/(1-EPS))
    v = arg*estrin(arg,p[1:])
    require(v.mag<Q(1,25) and v.err+fit<Q(2)**-53, "tail polynomial evaluation")
    print("Tail arithmetic incl. fit before exponential",float(v.err+fit))


def central(t):
    # The Maclaurin series alternates with decreasing terms on this interval.
    n = 32
    approx = [(-1)**j*G/((2*j+1)*factorial(j)) for j in range(n)]
    approx[0] -= 1
    w = Q(1,4)
    require(2*w**n/factorial(n) < Q(2)**-178, "central Taylor tail")

    for k,p in [(6,36),(11,55)]:
        poly = t["CENTRAL"+str(k)][0]
        diff = sum_poly(approx,[-x for x in poly])
        bounded(diff,[1],w,Q(2)**-p-Q(2)**-177)

        if k==6:
            poly = poly+[Q(0)]

        z = Bound(w, (EPS*w if k==11 else 0))
        val = Bound(1)*estrin(z,poly)
        bound = val.err + Q(2)**-p
        print("Central relative to x, before last addition",k,float(bound))
        require(bound<=(Q(2)**(-p+1) if k==6 else Q(2)**-51), "central rounding")

    for n,p in [(15,68),(24,117)]:
        require(2*w**(n+1)/((2*n+3)*factorial(n+1)) < Q(2)**-p, "wide central")



def exponential(t):
    # Integer powers let us check the table without evaluating exp again.
    g,m = t["BASE"][0]
    require(abs(g-G)<Q(2)**-113 and abs(m+1-G)<Q(2)**-116, "linear constants")

    for j,(hi,lo) in enumerate(t["EXP"]):
        v = hi+lo
        rad = Q(2)**-104
        require((v-rad)**32 < (G/2)**32*2**j and
                (v+rad)**32 > ((G+Q(2,GRID))/2)**32*2**j, "exponential table")
        v = hi+t["EXP_WIDE"][0][j]
        rad = Q(2)**-163
        require((v-rad)**32 < (G/2)**32*2**j and
                (v+rad)**32 > ((G+Q(2,GRID))/2)**32*2**j, "wide exponential table")
        require(Q(1,2)<hi<2 and abs(lo)<Q(2)**-53,"scale range")

    # ln(2)=2*atanh(1/3). Bound the tail by a geometric series.
    ln2 = sum(Q(2,(2*k+1)*3**(2*k+1)) for k in range(92))
    rad = Q(2)**-280
    require(Q(9,8)*Q(2,185*3**185)<rad, "logarithm series")
    inv = number("0x1.71547652b82fep5")
    hi = number("0x1.62e42fefap-6")
    lo = number("0x1.cf79abc9e3b3ap-45")
    step = (ln2+rad)/32
    require(abs(hi+lo-ln2/32)+rad < Q(2)**-95, "logarithm split")
    stored = t["LN"][0][0]
    require(abs(hi+stored-ln2/32)+rad < Q(2)**-155,"wide logarithm split")
    require(Q(float(stored))==lo, "rounding to binary64")

    # Adding 1/2 before truncation can shift the index by an extra rounding error.
    y = 28**2
    k_bound = Bound(y)
    k_bound = (k_bound*Bound(1,EPS))*Bound(inv)+Bound(Q(1,2))
    require(k_bound.mag+k_bound.err<2**16,"input for integer conversion")
    inv_err = abs(32/ln2-inv)+100*rad
    d = Q(1,2)+k_bound.err+y*inv_err
    require(d < Q(501,1000), "deviation from nearest integer")
    require((hi*2**42).denominator==1 and hi*2**42<2**37, "exact product")

    # The head product and the square are close enough for an exact subtraction by Sterbenz.
    b = Q(11,1000)
    require(d*step+2**16*abs(lo)+y*EPS < b and b<16/2, "reduction interval")

    # The leading product still fits exactly for k <= 2^20.
    xmax = 108**2
    require(xmax*inv+1<2**20 and 37+20<=64, "wide leading product")
    dev = Q(1,2)+xmax*inv_err+4*EPS*2**20
    require(dev*step+2**20*abs(stored)+xmax*EPS < b, "wide reduction interval")

    for n,bits in [(10,68),(15,117)]:
        trunc = b**(n+1)*Q(1,factorial(n+1))/(1-b/(n+2))
        require(trunc<Q(2)**-bits,"wide exponential series")

    # Splitting x at 26 bits keeps h*h and 2*h*l exact.
    sq_err = y*EPS
    ll = Q(y,2**50)
    first = Bound(sq_err+ll,(sq_err+ll)*EPS)
    sq_tail = first+Bound(ll,ll*EPS)
    low = Bound(2**16)*Bound(lo)+sq_tail
    red_err = low.err+2**16*Q(2)**-95
    r = Bound(d*step,red_err+EPS*(d*step+red_err))
    require(r.mag+r.err<b,"rounded exponential argument")

    # The quotient can round at compile time or at runtime.
    def c(n):
        value = Q(1,factorial(n))

        return Bound(value,value*EPS)

    r2 = r*r
    r4 = r2*r2
    v = r+r2*(Bound(Q(1,2))+r*c(3))
    w = (c(4)+r*c(5))+r2*(c(6)+r*c(7))
    e = v+r4*w
    e.err += b**8*Q(1,factorial(8))/(1-b/9)
    require(e.err<Q(2)**-56,"local exponential")
    print("Tail reduction, local exponential error",float(r.err),float(e.err))

    # Measure the residual of q = hi/x relative to hi.
    arg = Bound(Q(1,16),EPS/(8*(1-EPS)))
    p = arg*estrin(arg,t["TAIL16"][0])
    p.err += Q(2)**-61
    corr = (e+p)+e*p
    rel = Q(1,2**25)
    u = EPS+(1+EPS)*rel
    rem_err = EPS*(u+2*(EPS+(1+EPS)*rel*rel))+EPS**2*8

    # The binary64 reconstruction omits the product of lo and corr.
    adj = (Bound(EPS)+Bound(EPS,rem_err))+Bound(1)*corr
    err = (adj.err + EPS*(adj.mag+adj.err) + EPS*corr.mag + Q(2)**-102)
    rel_err = err/((1-EPS)*(1-corr.mag-EPS))
    require(rel_err<Q(2)**-51,"tail value before last addition")
    print("Tail relative error before last addition and scaling",float(rel_err))



def wide_exponential(t):
    # The wider reconstruction retains the low word times the correction.
    step = sum(Q(2,(2*k+1)*3**(2*k+1)) for k in range(92))/32
    inv = number("0x1.71547652b82fep5")
    hi = number("0x1.62e42fefap-6")
    lo = t["LN"][0][0]

    for j, (scale,_) in enumerate(t["EXP"]):
        require(abs(t["EXP_WIDE"][0][j]) <= scale*EPS, "relative low word")

    require(abs(inv*step-1)<EPS and abs(hi+lo-step)<Q(2)**-155, "reduction constants")

    for d,degree in ((64,10),(113,15)):
        u = Q(2)**(1-d)
        y = 108**2

        # Including the rounding of the square, multiply and addition.
        require(y*inv*(1+u)**3+1<2**20, "wide index")
        require(37+20<=d, "exact integer product")
        b = Q(11,1000)
        require(step/2+y*(EPS+6*u)+2**20*abs(lo)+Q(2)**-150 < b, "wide radius")
        rel = Q(2)**(1-d//2)

        # The split makes h*h, 2*h*l, and h*h - square exact.
        require(2*(d//2)<=d and d//2+(d+1)//2==d, "product bits")
        require(1-2*rel>Q(3,4) and y*u+b<8, "Sterbenz margins")
        e2 = y*(u+rel**2)
        e_square = 5*u*e2
        e_reduce = (e_square + 2**20*(Q(2)**-155+3*abs(lo)*u) +
                    2*u*(e2+2**20*abs(lo)) + 2*b*u)
        require(e_reduce<u/32,"wide square and exponential reduction")

        # Each term carries the divisions from the coefficient recurrence as well as the Horner roundings.
        e_local = 2*e_reduce + sum(b**j*((1+u)**(3*j)-1)/factorial(j)
                                  for j in range(1,degree+1))
        e_local += b**(degree+1)*2/factorial(degree+1)
        require(e_local<u/8,"wide local exponential")

        # The first two convergents bound the scaled tail between 1/(1 + t/2) and 1.
        a, p = Q(12,1000), Q(1,32)
        require(b/(1-b)<a and 1-Q(1,1+Q(1,32))<p, "correction size")
        ec = e_local*(1+p)+u*(1+a+e_local)/4+u/8
        require((a+p+a*p)*2 < Q(1,8) and ec<u/2, "correction evaluation")

        # Measure the residual in units of scale.hi.
        er = 8*u*(u+rel)
        e = (ec*(1+EPS)+8*EPS*u+Q(2)**-162+er+u/5)
        require(e*Q(10,9)<u,"wide reconstruction before final addition")
        print("Wide tail p =", d, "reduction", float(e_reduce),
              "relative error before final addition",float(e*Q(10,9)))


def endpoints():
    # For positive x, erfc(x) < exp(-x^2)/(x*sqrt(pi)).
    for d,cut,limit,denorm in ((24,4,11,-149),(53,6,28,-1074),
                               (64,7,108,-16445),(113,10,108,-16494)):
        exp_lo = sum(Q(cut**(2*j),factorial(j)) for j in range(256))
        require(Q(3,5)/(cut*exp_lo)<Q(2)**(-d-1), "saturation")
        require(limit**2 > (-denorm+1)*Q(694,1000), "complete underflow")

        # Here erfc differs from one by less than half the spacing below it.
        require(G<2 and G*Q(2)**(-d-2)<Q(2)**(-d-1), "tiny correction")

        if d>53:
            require(32*d+256<16382 and 2*(d+2)+256<16382,"wide exponent range")



def wide_cells(t):
    w = Q(5,128)

    for d,n in ((64,14),(113,22)):
        u = Q(2)**(1-d)
        worst = Q(0)

        for c,h,l,g in t["WIDE"]:
            a,tail,floor = expansion(c,w,n)
            require((h*Q(2)**(d-1-exponent(h))).denominator==1, "wide high exactly representable")

            # All derivative coefficients share the same error in the approximation to g.
            e = [abs(g-a[1])+u*abs(g)]
            e.append(c*e[0]+u*c*(abs(a[1])+e[0]))

            for j in range(2,n):
                s = c*j
                f = Q(2,j*(j+1))
                A = abs(a[j])*s
                B = abs(a[j-1])*(j-1)
                err = e[-1]*s+e[-2]*(j-1)
                err += (A+B+err)*((1+u)**3-1)
                e.append(err*f)

            # At most j multiplications and j-1 additions on z^j.
            low = abs(l)
            err = abs(h+l-a[0])+tail+u*abs(l)

            for j in range(1,n+1):
                err += w**j*(e[j-1]+(abs(a[j])+e[j-1])*((1+u)**(2*j-1)-1))
                low += w**j*abs(a[j])

            err += u*(low+err)
            worst = max(worst,err/floor)

        require(worst<3*u, "wide cell evaluation")
        print("Wide cell relative bound before final addition",d,float(worst))

    for d,n in ((64,15),(113,24)):
        u = Q(2)**(1-d)

        # Each term also includes the error in the rounded square.
        e = abs(t["BASE"][0][1]+1-G)+RADIUS
        e += Q(13,100)*((1+u)**3-1)

        for j in range(1,n+1):
            e += Q(1,4**j)*(G+RADIUS)*((1+u)**(4*j+5)-1)/((2*j+1)*factorial(j))

        e += Q(2,4**(n+1)*(2*n+3)*factorial(n+1))
        require(e<2*u, "wide central")
        print("Wide central absolute error relative to x before final addition",d,float(e))



def bind(src):
    circuit = Circuit(src)
    circuit.require("head", [
        "tail_size=(cpp::numeric_limits<T>::digits+1)/2;",
        "return Bits<T>(Bits<T>(x).uintval() & ~((U(1)<<tail_size)-1)).get_val();",
    ])
    circuit.require("scaled", [
        "const T result=ldexp_impl(x,k);if(Bits<T>(result).is_subnormal()){support::fenv::report_error(ERANGE,CCM_FE_UNDERFLOW | CCM_FE_INEXACT);}",
    ])
    circuit.require("cubic", [
        "return (p[0]+z*p[1])+z2*(p[2]+z*p[3]);",
    ])
    circuit.require("polynomial", [
        "z2=z*z;const double z4=z2*z2;const double a=cubic(z,z2,p)+z4*cubic(z,z2,p+4);",
        "if constexpr(N==8)return a;else{const double z8=z4*z4;const double b=cubic(z,z2,p+8);"
        "if constexpr(N==12)return a+z8*b;else return a+z8*(b+z4*cubic(z,z2,p+12));}",
    ])
    circuit.require(None, [
        "central_degree=cpp::numeric_limits<T>::digits==64?15:24;",
        "terms=cpp::numeric_limits<T>::digits==64?14:22;",
        "exp_degree=cpp::numeric_limits<T>::digits==64?10:15;",
    ])
    circuit.require("WidePolynomials", [
        "exponential[0]=1;for(unsigned j=1;j<=exp_degree;++j)exponential[j]=exponential[j-1]/T(j);",
        "residual[0]=T(TWO_OVER_ROOT_PI_MINUS_ONE);T u=T(TWO_OVER_ROOT_PI);",
        "for(unsigned j=1;j<=central_degree;++j){u=-u/T(j);residual[j]=u/T(2*j+1);}",
        "for(unsigned i=0;i<56;++i){const auto &row=WIDE[i];auto &p=coeff[i];p[0]=row.derivative;"
        "p[1]=row.center*row.derivative;for(unsigned j=2;j<terms;"
        "++j)p[j]=T(2)*(row.center*T(j)*p[j-1]-T(j-1)*p[j-2])/T(j*(j+1));}",
    ])
    circuit.require("central", [
        "const double v=static_cast<double>(x);const double z=v*v;",
        "p=digits==24?polynomial<8>(z,CENTRAL_F):polynomial<12>(z,CENTRAL_D);const double tail=v*p;",
        "if constexpr(!Complement)return static_cast<T>(v+(support::is_constant_evaluated()?tail:support::fp::rounding_barrier(tail)));",
        "const double h=head(v);return static_cast<T>((1.0-h)-((v-h)+tail));",
        "const T z=x*x;const auto &p=WIDE_POLY<T>.residual;",
        "n=WidePolynomials<T>::central_degree;T v=p[n];for(unsigned j=n;j>0;--j)v=p[j-1]+z*v;"
        "const T tail=x*v;",
        "if constexpr(!Complement)return x+(support::is_constant_evaluated()?tail:support::fp::rounding_barrier(tail));",
        "return (T(1)-h)-((x-h)+tail);",
    ])
    circuit.require("reflect", [
        "if constexpr(Complement)return x<0?T(2)-tail:tail;else return x<0?tail-T(1):T(1)-tail;",
    ])
    circuit.require("middle", [
        "const auto key = static_cast<cpp::uint32_t>(Bits<double>(static_cast<double>(a)).uintval()>>32);"
        "const auto section=(key>>20)-1022U;",
        "j=((key & 0xfffffU)>>(18-2*section))+OFFSETS[section];const auto &row=CELLS[j];",
        "z=row.center-static_cast<double>(a);const double q=polynomial<digits==24?8:12>(z,row.coeff);",
        "tail=row.hi+(row.lo+z*q);return static_cast<T>(reflect<Complement>(static_cast<double>(x),tail));",
        "index=static_cast<unsigned>(a*T(16))-8;const auto &row=WIDE[index];const T z=row.center-a;",
        "coeff=WIDE_POLY<T>.coeff[index];constexpr unsigned n=WidePolynomials<T>::terms;",
        "T p=coeff[n-1];for(unsigned j=n-1;j>0;--j)p=coeff[j-1]+z*p;"
        "return reflect<Complement>(x,row.hi+(row.lo+z*p));",
    ])
    circuit.require("square_tail", [
        "const T h=head(a),l=a-h;return ((h*h-square)+T(2)*h*l)+l*l;",
    ])
    circuit.require("exp_tail", [
        "r2=r*r;const double r4=r2*r2;const double lower_terms=r+r2*(0.5+r*(1.0/6));",
        "high=(1.0/24+r*(1.0/120))+r2*(1.0/720+r*(1.0/5040));return lower_terms+r4*high;",
        "n=WidePolynomials<T>::exp_degree;const auto &terms=WIDE_POLY<T>.exponential;",
        "T v=terms[n];for(unsigned j=n;j>2;--j)v=terms[j-1]+r*v;return r+r*r*v;",
    ])
    circuit.require("scaled_tail", [
        "if constexpr(d==53)return t*polynomial<16>(t,TAIL);",
        "n=d==64?20:44;constexpr auto coeff=d==64?TAIL_64:TAIL_113;",
        "T p=coeff[n-1];for(unsigned j=n-1;j>0;--j)p=coeff[j-1]+t*p;return t*p;",
    ])
    circuit.require("positive_tail", [
        "const E x=static_cast<E>(a),square=x*x;"
        "const int k=static_cast<int>(square*0x1.71547652b82fep5+0.5);",
        "const auto j=(0U-static_cast<unsigned>(k))&31U;const E high=SCALES[j].hi;",
        "low=d==53?E(SCALES[j].lo):E(SCALE_LO[j]);",
        "r=(E(k)*0x1.62e42fefap-6-square)+(E(k)*E(LN2_OVER_32_LO)-square_tail(x,square));",
        "e=exp_tail(r);const E p=scaled_tail(E(1)/square);const E corr=(e+p)+e*p;",
        "const E q=high/x;const E h=head(q),l=q-h;const E u=head(x),v=x-u;",
        "const E rem=(((high-h*u)-l*u)-h*v)-l*v;",
        "unit=d==53?low:low*(1+corr);const E val=q+((unit+rem)+high*corr)/x;",
        "return scaled(static_cast<T>(val),-((k+31)/32));",
    ])
    circuit.require("tiny", [
        "constexpr T correction=static_cast<T>(TWO_OVER_ROOT_PI_MINUS_ONE);",
        "return scaled(support::fp::generic_fma(y,correction,y),scale);",
    ])
    fenv = Circuit(src, "CCM_CONFIG_HAS_FENV", "CCMATH_HAS_FENV_EXCEPTIONS")
    fenv.require("tiny", [
        "if constexpr(support::fp::deterministic_math && cpp::is_same_v<T,double>){"
        "constexpr double correction=static_cast<double>(TWO_OVER_ROOT_PI_MINUS_ONE);"
        "return scaled(y+y*correction,scale);"
        "}else return scaled(y+y*static_cast<T>(TWO_OVER_ROOT_PI_MINUS_ONE),scale);",
    ])
    circuit.require("evaluate", [
        "if(CCM_LIKELY(exponent>=-d-2&&exponent<2)){if(exponent < -1)return central<Complement>(x);"
        "return middle<Complement>(x,bits.abs().get_val());"
        "}if(exponent < -d-2)return tiny<Complement>(bits);",
        "constexpr int saturation=d==24?4:d==53?6:d==64?7:10;if((!Complement||neg)&&a>=T(saturation))",
        "underflow=d==24?11:d==53?28:108;if(a>=T(underflow))return support::fp::underflow_result<T>();",
        "return reflect<Complement>(x,positive_tail(a));",
    ])

    for before, after in (
        ("row.lo", "row.hi"),
        ("18-2*section", "19-2*section"),
        ("OFFSETS[section]", "OFFSETS[0]"),
        ("digits==24?8:12", "digits==24?9:12"),
        ("p[j-2]", "p[j-1]"),
        ("support::fp::rounding_barrier(tail)", "tail"),
        ("0x1.62e42fefap-6", "0x1.62e42fefbp-6"),
        ("1.0/5040", "1.0/720"),
        ("T(2)*h*l", "T(3)*h*l"),
        ("low*(1+corr)", "low"),
        ("h*u", "h*v"),
        ("scaled_tail(E(1)/square)", "scaled_tail(E(2)/square)"),
        ("k+31", "k+32"),
        ("support::fp::generic_fma(y,correction,y)", "y"),
        ("a>=T(underflow)", "a>T(underflow)"),
        ("d==64?7:10", "d==64?7:11"),
    ):
        circuit.reject(before, after)

    fenv.reject("cpp::is_same_v<T,double>", "cpp::is_same_v<T,float>")
    fenv.reject("y+y*correction", "y-y*correction")
    fenv.reject("y+y*static_cast<T>(TWO_OVER_ROOT_PI_MINUS_ONE)", "y")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true", help="refit with Sollya 8")
    args = parser.parse_args()
    t = generated() if args.sollya else read_data()
    center_rows(t)
    central(t)
    tail(t)
    exponential(t)
    wide_cells(t)
    wide_exponential(t)
    endpoints()
    bind(sources.header("erf_impl.hpp"))

    if args.sollya:
        require(read_data()==t, "Sollya output differs")
        print("Matched",sum(a*b for a,b in SIZES.values()),"Gaussian table words")


if __name__ == "__main__":
    main()
