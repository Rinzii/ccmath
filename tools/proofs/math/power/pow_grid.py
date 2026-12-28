# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Bound the binary64 power approximation for normal inputs in round-to-nearest mode."""
import argparse
import math
from fractions import Fraction as Q
from math import comb
import subprocess
from small_powers import (HERE, L2, H2, LIB, POW, bind, source, constants,
                          require, exp_interval)


def two(e):
    return Q(2)**e


U = two(-53)
D = two(-7)
Z = Q(9,16)


def logfloor(x):
    e = x.numerator.bit_length() - x.denominator.bit_length()
    return e - (x < two(e))


def lattice(x):
    return 52 - logfloor(x)


def rounded_error(mag):
    # Includes an entire final binade if mag is right at a power of 2.
    return two(logfloor(mag)-53) if mag else Q(0)


def bound_poly(coeff, a, b, intervals=32):
    # The Bernstein coefficients bound the polynomial since the basis is nonnegative and sums to one.
    n = len(coeff)-1
    h = (b-a)/intervals
    peak = Q(0)
    matrix = [[Q(comb(i,j),comb(n,j)) for j in range(i+1)] for i in range(n+1)]
    for k in range(intervals):
        t = a+k*h
        powers = [t**j for j in range(n+1)]
        local = [h**i*sum(coeff[j]*comb(j,i)*powers[j-i] for j in range(i,n+1))
                 for i in range(n+1)]
        for row in matrix:
            peak = max(peak, abs(sum(x*y for x,y in zip(local, row))))
    return peak


def polynomial_errors(logc, expc, first):
    # The leading logarithm term is dyadic so its product can be exact.
    log = [Q(0)] + list(logc)
    log[1] += Q(369,256)
    exp = [Q(0),first] + list(expc)
    n = 13
    log += [Q(0)]*(1+n-len(log))
    exp += [Q(0)]*(1+n-len(exp))
    for j in range(1,n+1):
        log[j] -= (-1)**(j+1)/(j*L2)
        exp[j] -= (L2/64)**j/math.factorial(j)
    a = bound_poly(log, -D/2, D) + D**(n+1)/((n+1)*L2*(1-D))
    b = bound_poly(exp, -Z, Z) + 2*(H2*Z/64)**(n+1)/math.factorial(n+1)
    # For L near log(2), 1/L and exp(L*x/64) have Lipschitz constants below 3 and 1 here.
    return a + 3*(H2-L2), b + (H2-L2)


class Bound:
    """Track the value, absolute error, and grid spacing 2^-p to rule out underflow."""
    worst = 0

    def __init__(self, lo, hi=None, error=Q(0), grid=None):
        self.lo = Q(lo)
        self.hi = self.lo if hi is None else Q(hi)
        self.mag = max(abs(self.lo),abs(self.hi))
        self.error = error
        if grid is None:
            grid = self.lo.denominator.bit_length()-1
            require(self.hi == self.lo and (self.lo*2**grid).denominator == 1, "dyadic constant")
        if self.lo>0 or self.hi<0:
            grid = min(grid,lattice(min(abs(self.lo),abs(self.hi))))
        self.grid = grid

    def __add__(self,b):
        b = b if isinstance(b,Bound) else Bound(b)
        return rounded(self.lo+b.lo,self.hi+b.hi,self.error+b.error,max(self.grid,b.grid))

    def __mul__(self,b):
        b = b if isinstance(b,Bound) else Bound(b)
        endpoints = [x*y for x in [self.lo,self.hi] for y in [b.lo,b.hi]]
        error = self.error*b.mag + self.mag*b.error + self.error*b.error
        return rounded(min(endpoints),max(endpoints),error,self.grid+b.grid)


def rounded(lo,hi,error,grid):
    Bound.worst = max(Bound.worst,grid)
    mag = max(abs(lo),abs(hi))
    require(grid<=1022 and mag<two(1023),f"intermediate normal range, grid {grid}")
    r = rounded_error(mag)
    # A fused operation skips the intermediate rounding.
    return Bound(lo-r,hi+r,error+r,grid)


def row_log(c, rel_gap=two(-24)):
    # Within each cell the exact residual m*r - 1 is a multiple of 2^-60.
    d = Bound(-D/2,D,grid=60)
    linear = Q(369,256)
    a = linear*two(-16)
    require(a*two(68)<two(53), "high log product")
    data = constants(source(POW / "powf_data.hpp"), "LOG2_R_TD", 3*128)
    require(max(abs(x) for x in data[::3])<=two(-74),"log tail")
    require(max(abs(x) for x in data[1::3])<=two(-21),"log middle")
    require(all((x*2**140).denominator == 1 for x in data[1::3]), "middle grid")
    require(all((x*2**20).denominator==1 for x in data[2::3]),"log leading grid")
    # The leading logarithm fits in 27 bits on the 2^-23 grid.
    require(23+4+24<=53,"leading product")
    tail = Bound(-a,a,grid=68) + Bound(-two(-21),two(-21),grid=140)
    q = d*d
    p = Bound(c[1])+d*c[2]+q*(Bound(c[3])+d*c[4]+q*(Bound(c[5])+d*c[6]))
    lo = d*(Bound(c[0])+d*p)+tail
    # The subtraction y6 - y_hi is exact.
    low_mag = (lo.mag+9*rel_gap)*(1+U)**2
    low_err = lo.error + two(-74) + two(-124) + (lo.mag+9*rel_gap)*((1+U)**2-1)
    require(Q(1,2)+512*low_mag<Z*(1-U),"expanded exponential interval")
    # Since k is the nearest integer to h, Sterbenz gives an exact h - k.
    extra = U*(1+2*U)*low_mag
    return low_err + extra, 66+max(23,lo.grid), two(-54)+512*extra


def row_exp(c, first, zgrid, u, hbits=52, slopebits=27):
    z = Bound(-Z,Z,grid=zgrid)
    zhbits = hbits-slopebits
    zh_error = two(-zhbits-1)
    half_d = two(-slopebits-1)
    half_e = two(-hbits-1)
    # The stored slope already includes the scale factor 2^(j/64).
    emin = 1-half_e
    emax = Q(198,100)
    require(exp_interval(H2*63/64)[1]+half_e < emax,"largest leading value")
    dh = first*emax+half_d
    hmag = emax+Z*dh
    require(hmag*two(hbits)<two(53),"leading exp result")
    hmin = emin-Z*dh
    q = z*z
    a = Bound(c[0])+z*c[1]
    b = Bound(c[2])+z*c[3]
    poly = q*(a+q*(b+q*c[4]))
    # hi and dl tables are checked separately against exact enclosures.
    small = Bound(-zh_error,zh_error,grid=zgrid)*Bound(0,dh,grid=slopebits)
    small = small + (z*Bound(-half_d,half_d,grid=165)+Bound(-half_e,half_e,grid=165))
    rem = Bound(-u,u,grid=zgrid)*Bound(0,dh,grid=slopebits)
    lo = poly*Bound(emin,emax,grid=hbits)+(small+rem)
    # The low correction uses the leading slope throughout the interval.
    q1 = H2/64
    slope = (exp_interval(q1*(Z+u))[1]-1)*q1*emax
    slope += max(abs(first-H2/64),abs(first-L2/64))*emax + half_d
    # Both the constant and the slope residuals round to binary64.
    lost = half_e*(poly.mag+poly.error) + u*slope + (half_e+Z*half_d)*U
    return lo, lost, hmin


def check(logc, expc, first, gap=two(-24), hbits=52):
    le,ee = polynomial_errors(logc,expc,first)
    el,zgrid,u = row_log(logc,gap)
    lo,lost,hmin = row_exp(expc,first,zgrid,u,hbits)
    # Use the computed leading value as the denominator for the relative error.
    per=(el+le)*H2/64
    b=(lo.error+lost)/hmin + ee/(1-Z*first-two(-26))
    factor=1+lo.mag/hmin+b
    require(512*per < Q(1,2),"log perturbation")
    ybound=per*factor/(1-512*per)
    radius=two(-64)+512*two(-70)
    b+=U*(lo.mag/hmin+radius)
    print("log/exp approximation", float(le), float(ee))
    print("z grid",zgrid,"worst grid",Bound.worst,"log round",float(el),
          "exp round",float(lo.error),"lost",float(lost))
    print("base and per-y6", float(b), float(ybound),
          "units",float(b*2**64),float(ybound*2**70))
    require(b<3*two(-66)*(1-U)**2 and ybound<3*two(-72)*(1-U)**2, "acceptance radius")


def check_table(slopes, first):
    mid = constants(source(LIB / "__internal/support/common_math_constants.hpp"), "EXP2_MID1", 3*64)
    for i in range(64):
        a = exp_interval(L2*i/64)[0]
        b = exp_interval(H2*i/64)[1]
        hi, lo = mid[3*i+2], mid[3*i+1]
        dh, dl = slopes[2*i:2*i+2]
        require((hi*2**52).denominator == (dh*2**27).denominator == 1, f"row {i}, high grid")
        require((lo*2**165).denominator == (dl*2**165).denominator == 1, f"row {i}, low grid")
        require(b-U<=hi<=a+U and abs(lo)<=U, f"row {i}, exp high")
        require(b-U**2<=hi+lo<=a+U**2, f"row {i}, exp tail")
        step = two(-28)
        require(b*first-step<=dh<=a*first+step and abs(dl)<=step, f"row {i}, slope high")
        require(b*first-step*U<=dh+dl<=a*first+step*U, f"row {i}, slope tail")


def compare_sollya(logc, expc, first, slopes):
    cmd = ["sollya", "--noprompt", "--warnonstderr", str(HERE / "pow_grid.sollya")]
    lines = subprocess.run(cmd, text=True, check=True, stdout=subprocess.PIPE).stdout.splitlines()
    def words(key):
        return [Q(float.fromhex(x)) for row in lines if row.startswith(key+" ") for x in row.split()[1:]]
    require(words("LOG")==logc and words("EXP")==expc, "grid polynomial coefficient mismatch")
    require(sum(words("LINEAR"))==first and words("SLOPE")==slopes, "grid slope mismatch")
    require(words("LOG_ERROR")[0]<two(-68) and words("EXP_ERROR")[0]<two(-69), "grid approximation")
    print("Sollya confirms the 12 grid coefficients and 64 slope pairs")



def bindings(impl):
    circuit = [
        "offset=h+0x1.8p52;",
        "k=offset-0x1.8p52;",
        "id=Bits(offset).uintval();",
        "slope=SLOPES[id&63];",
        "value=support::constants::EXP2_MID1[id&63];",
        "rem=types::exact_add(h-k,l);",
        "z=rem.hi;",
        "zh=(z+0x1.8p27)-0x1.8p27;",
        "hi=value.hi+zh*slope.hi;",
        "u=(z-zh)*slope.hi+(slope.lo*z+value.mid);",
        "z2=z*z;",
        "a=z*EXP_COEFFS[1]+EXP_COEFFS[0];",
        "b=z*EXP_COEFFS[3]+EXP_COEFFS[2];",
        "p=a+z2*(b+z2*EXP_COEFFS[4]);",
        "lo=(z2*p)*value.hi+(u+rem.lo*slope.hi);",
        "err=hi*(0x1.8p-65+Bits::abs_value(y6)*0x1.8p-71);",
        "left=hi+(lo-err);",
        "right=hi+(lo+err);",
        "if(left!=right)return 0.0;",
        "shifted=_mm_slli_epi64(_mm_castpd_si128(_mm_set_sd(offset)),46);",
        "biased=_mm_add_epi64(shifted,_mm_castpd_si128(_mm_set_sd(1.0)));",
        "scale=_mm_castsi128_pd(_mm_and_si128(biased,_mm_set_epi64x(0,0x7ff0000000000000LL)));",
        "return left*_mm_cvtsd_f64(scale);",
        "return left*Bits(Bits(1.0).uintval()+((id&~std::uint64_t{63})<<46)).get_val();",
        "x=Bits(base).uintval();",
        "y=Bits(exp).uintval()&~Bits::sign_mask;",
        "eligible=x-Bits(0x1p-8).uintval()<Bits(0x1p8).uintval()-Bits(0x1p-8).uintval()&&"
        "x!=Bits(1.0).uintval()&&y-Bits(0x1p-20).uintval()<Bits(8.0).uintval()-Bits(0x1p-20).uintval()&&"
        "(y&((std::uint64_t{1}<<39)-1))!=0;",
        "if(!eligible||!support::fenv::rounding_mode_is_round_to_nearest())return 0.0;",
        "y6=exp*64.0;",
        "i=static_cast<unsigned>(x>>45)&127U;",
        "e=static_cast<int>(x>>52)-1023;",
        "keep=_mm_castsi128_pd(_mm_set_epi64x(0,0x000fffffffffffffLL));",
        "value=_mm_or_pd(_mm_set_sd(1.0),_mm_and_pd(_mm_set_sd(base),keep));",
        "m=_mm_cvtsd_f64(value);",
        "c=_mm_cvtsd_f64(_mm_and_pd(value,_mm_castsi128_pd(_mm_set_epi64x(0,-(1LL<<45)))));",
        "m=Bits((x&Bits::fraction_mask)|Bits(1.0).uintval()).get_val();",
        "c=Bits(Bits(m).uintval()&~((std::uint64_t{1}<<45)-1)).get_val();",
        "r=support::constants::RD[i];",
        "d=rt::use_fused_multiply_add?support::multiply_add(r,m,-1.0):r*(m-c)+support::constants::CD[i];",
        "t=LOG2_R_TD[i];",
        "d0=(d+0x1.8p37)-0x1.8p37;",
        "c0=369.0/256;",
        "hi=(e+t.hi)+d0*c0;",
        "p=pow_quintic<1,true>(d,d*d,pow_grid::LOG_COEFFS);",
        "a=(d-d0)*c0+t.mid;",
        "lo=d*(pow_grid::LOG_COEFFS[0]+d*p)+a;",
        "yhi=static_cast<double>(support::fp::narrow_eval(static_cast<float>(y6)));",
        "h=yhi*hi;",
        "l=(y6-yhi)*hi+y6*lo;",
        "return pow_grid::reconstruct(h,l,y6);",
    ]
    bind(impl, circuit)
    bind(source(POW / "kernel.hpp"), [
        "std::numeric_limits<T>::digits<=53&&!support::fp::has_excess_precision<double>",
        "if(!support::is_constant_evaluated())",
        "quick=static_cast<T>(impl::internal::impl::bounded_pow(static_cast<double>(base),static_cast<double>(exp)));",
        "if(quick!=0)return quick;",
    ])
    for token in ("0x1.8p-65", "0x1.8p27", "369.0", "t.mid", "rem.lo", "0x1.8p-71",
                  "0x7ff0000000000000LL", "EXP_COEFFS[4]", "0x1p-8", "rounding_mode_is_round_to_nearest"):
        try:
            bind(impl.replace(token, "INVALID"), circuit)
        except ValueError:
            continue
        raise AssertionError("negative control passed " + token)


def scale_bits():
    # Negative k also needs the wrapping shift used to construct the scale.
    for k in range(-512*9, 512*9+1):
        bits = 0x4338000000000000 + k
        mask = (1 << 64)-1
        one = 1023 << 52
        scalar = (one + ((bits & ~63) << 46)) & mask
        win32 = (one + (bits << 46)) & (2047 << 52)
        require(bits & 63 == k % 64 and scalar == win32 == (1023 + k//64) << 52, "scale")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true")
    args = parser.parse_args()
    impl = source(POW / "pow_grid.hpp")
    bindings(impl)
    scale_bits()
    logc = constants(impl, "LOG_COEFFS", 7)
    expc = constants(impl, "EXP_COEFFS", 5)
    slopes = constants(impl, "SLOPES", 128)
    first = Q(float.fromhex("0x1.62e42fefa39efp-7")) + Q(float.fromhex("0x1.b9f806388aa64p-62"))
    check_table(slopes, first)
    check(logc, expc, first)
    if args.sollya:
        compare_sollya(logc, expc, first, slopes)


if __name__ == "__main__":
    main()
