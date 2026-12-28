#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Check the shared sine and cosine table and its binary32 and binary64 evaluations."""
import argparse
from fractions import Fraction as Q
import re
from sincosf import Bound, EPS, PI, RADIUS, LIB, SOURCE, require, binary64, series
from sincosf import pairs, DATA, array, value, check, regenerate, bind

TABLE = LIB/"sincos_grid.hpp"


def check_index():
    # Allow an extra rounding on x87 before discarding the low 20 bits.
    bias = value("0x1.800001008p+27")
    unit = Q(2)**-25
    error = 2*unit
    base = Q(3,2)*2**27
    require(bias-base == 8+Q(1,64) and binary64(bias), "index offset")
    require(2**27 < bias-8-error < bias+8+error < 2**28, "index binade")
    require((base/unit) % 2**32 == 0 and 2**20*unit == Q(1,32), "index bits")
    require(0 <= bias-8-error-base and bias+8+error-base < 513*Q(1,32), "index range")
    require(error+Q(2)**-51 < Q(2)**-22, "grid radius")
    # Outside [-1/2, 1/2] the binary64 spacing is at least 2^-53.
    require(6*54+36 < 1022 and 8*54+32 < 1022, "normal products")


def cells(rows):
    """Check the binary64 words without any transcendental library."""
    from math import factorial
    require(len(rows)==257, "number of centers")
    threshold = Q(17,512)
    radius = Q(1,64)+Q(2)**-12
    for j, row in enumerate(rows):
        target = Q(j,32)
        n = int(2*target/PI + Q(1,2))
        require(0 <= n <= 5, "quadrant index")
        ideal = n*PI/2
        distance = abs(target-ideal)
        require(distance+4*RADIUS < (PI-RADIUS)/4, "nearest multiple")
        require(abs(distance-threshold) > 4*RADIUS, "cell assignment")
        special = distance<threshold
        center = Q(float(ideal)) if special else target
        x,sh,ch,sl,cl = row
        require(x==center and all(binary64(c) for c in row), "exact words")
        require(x==0 or 2*radius < x or special, "regular Sterbenz lower")
        if special and n:
            # 1 < |center| < 8. Adjacent spacings are both U.
            e = n.bit_length()-1
            while Q(2)**(e+1)<x:
                e+=1
            u = Q(2)**(e-52)
            require(Q(2)**e+u<x<Q(2)**(e+1)-u, "center binade")
            require(x/(u*2**29) != int(x/(u*2**29)), "binary32 misses center")
            require(abs(x-ideal)+4*RADIUS < Q(7,20)*u, "center near root")
            require(threshold+radius < x/2, "special Sterbenz lower")
        # The sine and cosine series decrease in magnitude from the fifth term onward on [0, 8].
        for lane, (hi,lo) in enumerate(((ch,cl),(sh,sl))):
            y = sum((-1)**k*x**(2*k+lane)/factorial(2*k+lane) for k in range(60))
            err = x**(120+lane)/factorial(120+lane)
            if special and (n+lane)%2==1:
                require(hi==0 and abs(lo)<Q(2)**-51, "root high word")
                if n:
                    require(abs(lo)<Q(7,20)*u, "root magnitude")
                    require(abs(y-lo)+err<=u*Q(2)**-55, "root low word")
                else:
                    require(lo==0, "origin")
            else:
                if special:
                    require(abs(hi)==1 and abs(lo)<=Q(2)**-102, "unit entry")
                require(abs(hi)<=1 and abs(lo)<=EPS/2, "split sizes")
                require(abs(y-hi)+err<=abs(hi)*EPS/2, "high")
            require(abs(y-hi-lo)+err<=abs(lo)*EPS/2, "low")
    print("Checked all binary64 centers and split sine/cosine entries")


def check_direct(pairs):
    # Since x*x <= 1/4, rounding costs at most one spacing below 1/4.
    r = Q(1,2)
    z = Bound(r*r, Q(2)**-55)
    z2 = z*z
    z4 = z2*z2
    for lane, (name, bits) in enumerate((("sinc",63), ("cos",62))):
        row = [p[lane] for p in pairs]
        require(len(row)==6 and all(Q(2)**-36 < abs(v) <= 1 for v in row),
                "direct coefficient range")
        series(name, row, r*r, bits, 18)
        a,b,c,d,e,f = map(Bound,row)
        lo,mid,hi = a+z*b,c+z*d,e+z*f
        if lane == 1:
            # The positive second term keeps the first sum in [-1/2, 0].
            require(row[0]==-Q(1,2) and 0<row[1]<Q(1,20), "cos leading terms")
            lo = Bound(Q(1,2), (z*b).err + Q(2)**-54)
        p = (lo+z2*mid)+z4*hi
        if lane==0:
            absolute = ((Bound(1)*z)*p).err
            unit = (1-r*r/6)*Q(2)**-53
        else:
            # The terms after -1/2 reduce the magnitude of the cosine correction.
            require(Q(1,25)<row[1]<Q(1,20), "positive slope")
            tail = sum(abs(t) for t in row[2:])
            require(tail<Q(1,400), "cos tail")
            m = Q(1,4)*(Q(1,2)-Q(1,25)*Q(1,4)+tail*Q(1,16))
            before = z.mag*p.err + z.err*(p.mag+p.err)
            require(m+before < Q(1,8), "last product binade")
            absolute = before+Q(2)**-56
            unit = Q(2)**-53
        ulp = (absolute+Q(2)**-bits)/unit
        print(name,"before final addition",float(ulp),"ulp")
        require(ulp<1, "direct rounding error")


def poly_bounds(r,coeff):
    # Counting each multiply and add separately covers the unfused evaluation.
    z = Bound(r)*Bound(r)
    z2 = z*z
    def eval4(c):
        a,b,c,d=map(Bound,c)
        return (a+z*b)+z2*(c+z*d)
    s,c = [eval4(p) for p in zip(*coeff)]
    return z,s,c


def interpolation(coeff,bits=(69,73)):
    R = Q(1,64) + Q(1,2**22)
    special = R + Q(17,512)
    require(special < Q(49,1000) < (PI-RADIUS)/64, "fit interval")
    for j,key in enumerate(("sinc","cos")):
        series(key,[v[j] for v in coeff],special**2,bits[j],14)
    fit_s,fit_c = (Q(2)**-b for b in bits)
    z,s,c = poly_bounds(R,coeff)
    # Outside the special cells the leading term is more than twice the magnitude of the linear correction.
    t = Q(17,512)
    lo = t-t**3/6
    upper = 1 - t*t/2 + t**4/24
    require((upper+EPS)*R<Q(1,64) and lo-EPS>Q(1,32), "table magnitudes")
    require((t-R)-(t-R)**3/6>Q(1,64), "result binade")
    # Since |sinc(r)| <= 1, multiplying by it cannot amplify the error in br.
    err_br = Q(2)**-59
    a = Bound(1)
    br = Bound(Q(1,64))
    al,bl = Bound(EPS/2),Bound(EPS/2)
    # Sterbenz makes a - h exact but adding br can still round.
    add_error = EPS*(1+br.mag)
    delta = Bound(add_error, EPS*add_error)
    corr = (al+(Bound(R)*bl+z*(a*c+br*s))) + delta
    # Terms of degree two and higher omit the low table words.
    trunc = al.mag*R**2/2 + bl.mag*R**3/6 + 2*EPS**2
    norm = (corr.err + trunc + err_br + fit_c + br.mag*fit_s)*2**58
    print("Regular cells before final addition",float(norm),"ulp")
    require(norm<1,"regular cells")

    z,s,c = poly_bounds(special,coeff)
    # At a unit entry br is zero so the leading sum is exact.
    tiny = Q(2)**-51
    near_one = Bound(tiny**2)
    near_zero = Bound(tiny)
    corr = (near_one+(Bound(special)*near_zero+z*c)) + Bound(0)
    trunc = tiny*special**3/6 + 2*tiny**2
    unit = (corr.err+trunc+fit_c)*2**53
    require(1-special**2/2-tiny>Q(1,2), "unit binade")
    print("Unit cells before final addition",float(unit),"ulp")
    require(unit<1,"unit cells")

    # At a zero entry br is exactly r or -r.
    t = near_one + z*s
    weight = t.err + fit_s + 2*tiny**2
    m = Q(7,20)
    lower = 1-special**2/6
    # The nearest center is within 0.35 ulp of a multiple of pi/2 so the low sine is below half an ulp.
    require(lower-m-2*tiny>Q(1,2) and m+4*(t.mag+weight)<Q(1,2), "adjacent zeros")
    adjacent = (4*weight + Q(3)*Q(2)**-55 + m*(4*Q(2)**-50)**2/2)*2**53
    require(adjacent<1,"zero neighbors")
    # For larger |r| the low sine contributes at most m/4 relative to |r|.
    budget = weight + Q(2)**-57 + EPS*(m/4+t.mag+t.err) + tiny*special/2
    larger = budget*2**53/(lower-m/4-2*tiny)
    print("Zero cells before final addition",float(adjacent),float(larger),"ulp")
    require(larger<1,"zero cells")

def float_grid(coeff):
    """Check the shared reduction and the binary32 polynomial on every cell."""
    # Adding the bias takes at most 36 bits so binary64 and x87 introduce no extra rounding.
    bias = value("0x1.81008p+11")
    unit = Q(2)**-12
    base = 3*2**10
    require(bias-base == 8+Q(1,64) and bias/unit == int(bias/unit), "binary32 bias")
    require(2**11 < bias-8-unit < bias+8+unit < 2**12, "binary32 binade")
    require((base/unit)%2**17 == 0 and 128*unit == Q(1,32), "binary32 selector")
    require(0 <= bias-8-unit-base and bias+8+unit-base < Q(513,32), "binary32 keys")
    radius = Q(1,64)+unit
    threshold = Q(17,512)
    r = radius+threshold
    require(r < (PI-RADIUS)/64, "binary32 grid reduction")
    for j, name in enumerate(("sincf", "cosf")):
        series(name, [p[j] for p in coeff], r*r, (43,40)[j], 14)
    z = Bound(r)*Bound(r)
    sp, cp = (Bound(a)+z*Bound(b) for a,b in zip(*coeff))
    # In ordinary cells the linear term has magnitude below half the leading term.
    lo = threshold - threshold**3/6
    require(radius/lo < Q(1,2) and r/(1-Q(2)**-100) < Q(1,2), "binary32 br")
    # The rounded center is not representable in binary32 so a nonzero residual is at least one local spacing.
    m = Q(7,20)
    require(1-r*r/6-m-2*EPS > Q(3,5), "binary32 near zero")
    for magnitude, ratio, lower in ((1,Q(1,2),1-r*r/2-Q(1,2)), (m,1,Q(3,5))):
        a = Bound(magnitude, 2*EPS*magnitude)
        br = Bound(ratio, 3*EPS)
        result = (a+br)+z*(a*cp+br*sp)
        error = (result.err+magnitude*Q(2)**-40+ratio*Q(2)**-43)/lower
        print("Grid binary32 relative error before conversion",float(error))
        require(error < Q(2)**-37, "binary32 grid evaluation")


def load_sollya(rows):
    grid = [[value(x) for x in row[1:]] for row in rows if row[0]=="COARSE"]

    def coefficients(n, d):
        pairs = [(value(row[3]), value(row[4])) for row in rows
                 if row[0]=="PAIR" and (value(row[1]),value(row[2]))==(n,d)]
        require(len(pairs)==d, "number of coefficient rows")
        return pairs

    return grid, coefficients(1,6)


def cpp(value):
    require(binary64(value), "exact binary64 literal")
    digits,exp = float(value).hex().split("p")
    return digits.rstrip("0").rstrip(".")+"p"+exp


def generate(grid, direct):
    def rows(name, typ, dim, data):
        print(f"\tinline constexpr {typ} {name}{dim} = {{")
        for row in data:
            print("\t\t{" + ", ".join(map(cpp,row)) + "},")
        print("\t};")

    rows("SMALL", "double", "[2][6]", zip(*direct))
    rows("CENTERS", "GridSample", "[257]", grid)


def literals(sollya):
    words = array(TABLE, "CENTERS", 5*257)
    grid = [words[j:j+5] for j in range(0,len(words),5)]
    p = array(TABLE, "SMALL", 12)
    direct = list(zip(p[:6],p[6:]))
    c = array(DATA, "POLY", 8)
    coeff = list(zip(c[::2],c[1::2]))
    require(all(binary64(v) for v in p+c), "coefficient precision")
    if sollya:
        generated = load_sollya(regenerate("trig/sincos_grid.sollya"))
        for name,a,b in zip(("centers","direct"),(grid,direct),generated):
            check("binary64 "+name,[v for row in a for v in row],[v for row in b for v in row])
    return grid, direct, coeff


def bind_paths(src, grid):
    bind(grid, [
        "struct GridSample { double center; double sin_hi; double cos_hi;"
        "double sin_lo; double cos_lo; };",
        "struct Row { double sin_hi; double cos_hi; double sin_lo; double cos_lo; };",
        "Row values[513]{}; double center[513]{};",
        "for(unsigned j=0; j<=256; ++j) { const auto &p = CENTERS[j];"
        "center[256-j] = -p.center; center[256+j]=p.center;"
        "values[256-j]={-p.sin_hi,p.cos_hi,-p.sin_lo,p.cos_lo};"
        "values[256+j]={p.sin_hi,p.cos_hi,p.sin_lo,p.cos_lo}; }",
        "alignas(64) inline constexpr Grid GRID{};",
    ])
    bind(src, [
        "digits <= 53 ? 0x1p-27F",
        "if constexpr (digits==53) { constexpr auto first=Bits(tiny).uintval()+1U;"
        "constexpr auto half=Bits(T{0.5}).uintval();"
        "if(mag-first<half-Bits(tiny).uintval()) {"
        "const double a=static_cast<double>(x);"
        "const double z=a*a; const double z2=z*z;"
        "const auto &c=data::SMALL[IsSin?0:1];"
        "const double p=((c[0]+z*c[1])+z2*(c[2]+z*c[3]))+(z2*z2)*(c[4]+z*c[5]);"
        "if constexpr(IsSin) return static_cast<T>(support::multiply_add(a*z,p,a));"
        "else return static_cast<T>(support::multiply_add(z,p,1.0)); }"
        "if(CCM_LIKELY(mag-(half+1U)<Bits(T{8}).uintval()-half)){"
        "const double v=static_cast<double>(x);"
        "const double shifted=support::fp::narrow_eval(v+0x1.800001008p+27);"
        "const auto key=static_cast<std::uint32_t>(FPBits(shifted).uintval())>>20;"
        "const auto &entry=data::GRID.values[key];"
        "const double r=v-data::GRID.center[key];"
        "const double a=IsSin?entry.sin_hi:entry.cos_hi;"
        "const double b=IsSin?entry.cos_hi:-entry.sin_hi;"
        "const double a_lo=IsSin?entry.sin_lo:entry.cos_lo;"
        "const double b_lo=IsSin?entry.cos_lo:-entry.sin_lo;"
        "const double br=b*r; const double z=r*r;"
        "const auto poly=polynomials(z,data::POLY);"
        "const double h=a+br; const double p=support::multiply_add(br,poly.sine,a*poly.cosine);"
        "const double q=a_lo+support::multiply_add(z,p,r*b_lo)+((a-h)+br);"
        "return static_cast<T>(h+q); } }",
        "return packed_polynomials<Pack>(z,coeff);",
        "const auto eval=[z,&coeff](unsigned lane) {"
        "const double low=support::multiply_add(z,coeff[1][lane],coeff[0][lane]);"
        "const double high=support::multiply_add(z,coeff[3][lane],coeff[2][lane]);"
        "return support::multiply_add(z*z,high,low); }; return {eval(0),eval(1)};",
        "const auto low=multiply_add(v,Pack::load(coeff[1]),Pack::load(coeff[0]));"
        "const auto high=multiply_add(v,Pack::load(coeff[3]),Pack::load(coeff[2]));"
        "double pair[2]{}; multiply_add(v*v,high,low).store(pair); return {pair[0],pair[1]};",
    ])


def check_source():
    src, table = (re.sub(r"[ \t]+","",path.read_text(encoding="utf8")) for path in (SOURCE,TABLE))
    bind_paths(src,table)
    for token in ("0x1p-27F","T{0.5}","half+1U","T{8}","z2*z2","0x1.800001008p+27",">>20",
                  "center[key]","entry.sin_lo","r*b_lo","((a-h)+br)","256-j","p.cos_lo",
                  "coeff[1][lane]","coeff[3])"):
        try:
            bind_paths(src.replace(token,"INVALID"),table.replace(token,"INVALID"))
        except ArithmeticError:
            continue
        raise AssertionError("accepted changed expression "+token)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya",action="store_true",help="check generated literals against Sollya 8")
    parser.add_argument("--generate",action="store_true",help="emit the C++ initializer lists from Sollya")
    args = parser.parse_args()
    if args.generate:
        generate(*load_sollya(regenerate("trig/sincos_grid.sollya")))
        return
    grid, direct, coeff = literals(args.sollya)
    check_index()
    cells(grid)
    check_direct(direct)
    interpolation(coeff)
    float_grid(pairs("SINCOSF_REDUCED",2))
    check_source()


if __name__ == "__main__":
    main()
