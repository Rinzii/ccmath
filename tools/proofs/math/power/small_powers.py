# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Check the binary32 power approximation and short exponentiation chains."""
import argparse
import math
import sys
from fractions import Fraction as Q
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from check_reduction import WIN32
from cpp_circuit import Circuit
from cpp_source import find, function, identifier, initializer, numbers, parse, value
from proof_sources import sources, sollya


def require(condition, message):
    if not condition:
        raise ValueError(message)


def constants(root, name, count):
    element = "double" if name == "COEFFS" else None
    table = initializer(root, name, array=True, element=element)
    values = [value(word) for word in numbers(table)]
    require(len(values) == count, "unexpected number of values for " + name)
    require(all(Q(float(x)) == x for x in values), f"{name} contains an inexact binary64 literal")

    return values


def verify_sollya(log_rows, exp_rows):
    lines = sollya("pow_tables.sollya").splitlines()
    expected = log_rows + exp_rows
    require(len(lines) == len(expected), "unexpected Sollya output")

    for i, (line, row) in enumerate(zip(lines, expected)):
        emitted = [Q(float.fromhex(x)) for x in line.split()]
        require(row == emitted, f"Sollya row {i} mismatch: {line}")

    print("Sollya agrees on all 960 power table words")


def log_interval(r):
    # For 1 <= r <= 2 each omitted term in the atanh series is at most a ninth of the preceding one.
    z = (r - 1) / (r + 1)
    require(0 <= z <= Q(1, 3), "log argument")
    s = sum(2*z**k/k for k in range(1, 125, 2))

    return s, s + 2*z**125/(125*(1-z*z))


L, H = log_interval(Q(2))
U = Q(2)**-52  # one relative ulp, valid for all four directions


def exp_interval(t, n=48):
    # exp(t) with 0 <= t <= 1, positive tail.
    require(0 <= t <= 1, "exp argument")
    s = sum(t**k / math.factorial(k) for k in range(n))

    return s, s + 2*t**n / math.factorial(n)


def tables(sollya):
    shared = parse(sources.header("common_math_constants.hpp"))
    rd = constants(shared, "RD", 128)
    cd = constants(shared, "CD", 128)
    lr = constants(shared, "LOG2_R", 128)
    td = constants(parse(sources.header("powf_data.hpp")), "LOG2_R_TD", 3*128)
    mid = constants(shared, "EXP2_MID1", 3*64)
    logs, exps = [], []

    for i, r in enumerate(rd):
        c = 1 + Q(i, 128)
        expected = Q(math.ceil(255/c), 256) if i else Q(1)
        require(r == expected and cd[i] == r*c-1, f"CD/RD[{i}]")

        # The 1/128 cell width keeps the binary64 residual on a 2^-60 grid.
        require(-Q(1,256) <= cd[i] and cd[i]+r/128 <= Q(1,128), f"cell {i}")
        lo, hi = log_interval(1/r)
        require(hi/L-U <= lr[i] <= lo/H+U, f"LOG2_R[{i}]")
        row = td[3*i:3*i+3]
        require(hi/L-Q(2)**-124 <= sum(row) <= lo/H+Q(2)**-124, f"LOG2_R_TD[{i}]")
        logs.append([r, cd[i], lr[i]] + row)

    # A fixed rational enclosure keeps the denominators manageable when raising log(2) to large powers.
    for i in range(64):
        row = mid[3*i:3*i+3]
        a = exp_interval(L2*i/64)[0]
        b = exp_interval(H2*i/64)[1]
        require(b-U <= row[2] <= a+U, f"EXP2_MID1[{i}].hi")
        require(b-Q(2)**-150 <= sum(row) <= a+Q(2)**-150, f"EXP2_MID1[{i}]")
        exps.append(row)

    if sollya:
        verify_sollya(logs, exps)


L2 = Q(math.floor(L*2**190), 2**190)
H2 = Q(math.ceil(H*2**190), 2**190)


def float_path():
    # Trailing zeros in the significand reduce the denominator after cancellation.
    require(min(23-2-9, 52-2-38) >= 12, "exact power guard")
    logc = constants(parse(sources.header("powf_impl.hpp")), "COEFFS", 6)
    expc = constants(parse(sources.header("pow_impl.hpp")), "POW_EXP2_COEFFS", 6)
    d = Q(1,128)

    # The sum of absolute coefficient errors bounds either sign of the argument.
    log_err = d**7 / (7*L*(1-d))

    for k, c in enumerate(logc, 1):
        log_err += max(abs(c-(-1)**(k+1)/(k*z)) for z in (L,H))*d**k

    q = H/64
    exp_err = 2*q**6/math.factorial(6)

    for k,c in enumerate(expc):
        exp_err += max(abs(c-(z/64)**k/math.factorial(k)) for z in (L,H))

    # The squared argument contributes its rounding error each time we use it.
    def evaluation(coeff, radius):
        mag = sum(abs(c)*radius**k for k,c in enumerate(coeff))

        return mag*((1+U)**12-1)

    log_err += d*evaluation(logc,d)
    log_err += 31*U  # includes the one-ulp table bound
    exp_err += evaluation(expc,1)

    # The offset rounds the index before the subtraction that forms t.
    scaled_error = 8*H*log_err + U
    require(scaled_error < Q(1,2), "exp input error")
    rel = (1+2*scaled_error)*(1+2*exp_err)*(1+U)**2-1

    # The rejection interval also has to cover the other side of each midpoint.
    require(rel/(1-rel) < 8192*Q(2)**-53, f"float bound {float(rel)}")
    print(f"powf relative error before narrowing <= {float(rel):.4g}")


def products():
    # The opposing terms are within a factor of two so the leading subtraction is exact.
    delta = Q(2)**-25
    cross = 2*delta*((1+U)**2-1)
    B = Q(2)**-73
    require(cross+(Q(2)**-43+cross)*U < B, "residual error")

    # The high word accumulates rounding error at each multiplication or root.
    H = 128*U
    low = 2*H
    require((1+U)/(1-U)**64-1 < H, "high part")
    require(1-(1-U)/(1+U)**64 < H, "high part reciprocal")
    require(65*4*B < H and H < Q(2)**-43, "low part")

    # The omitted low product and the errors in the reciprocal and root corrections are quadratic in H.
    local = 2*B*(1+H)**4 + 4*low**2 + 16*low*((1+U)**10-1)

    # Count a squared subexpression twice when propagating its error.
    require(local+(2*H+H**2)*65*4*B < 4*B, "local pair error")

    for n, radius, gap in [(11, 65, 64), (65, 61, 512)]:
        # Monotonicity lets us accept the result when both interval endpoints round to the same value.
        rad = Q(2)**-radius
        require(n*4*B+U*(low+rad*(1+H)) < rad*(1-H), "power interval")

        # The binary32 path computes only the high parts in binary64.
        require((1+U)/(1-U)**n-1 < gap*Q(2)**-53, "binary32 interval")

    # The smallest scale comes from x^10 at x = 2^-64.
    require(max(64*10,8*64)+4*53 < 1022, "binary64 exponent budget")
    require(max(8*10,1*64)+1 < 126, "binary32 exponent budget")
    print("Short and binary power intervals enclose the accumulated errors")


def product_circuit():
    product = sources.header("multiply_add.hpp")
    fused = "return support::fused_multiply_add(a, b, offset);"
    split = [
        "mask=support::mask_trailing_zeros<typename Bits::storage_type,"
        "(cpp::numeric_limits<T>::digits+1)/2>();",
        "a_hi=Bits(Bits(a).uintval() & mask).get_val()",
        "b_hi=Bits(Bits(b).uintval() & mask).get_val()",
        "return (a_hi*b_hi+offset)+(a_hi*(b-b_hi)+(a-a_hi)*b);",
    ]
    Circuit(product).require("product_residual", [fused, *split], ordered=True)
    Circuit(product, *WIN32).require("product_residual", [
        fused, split[0],
        "keep=_mm_castsi128_pd(_mm_set_epi64x(0,-(1LL<<27)))",
        "x=_mm_cvtsd_f64(_mm_and_pd(_mm_set_sd(a),keep))",
        "y=_mm_cvtsd_f64(_mm_and_pd(_mm_set_sd(b),keep))",
        "return (x*y+offset)+(x*(b-y)+(a-x)*b);",
        *split[1:],
    ], ordered=True)

    rounding = sources.header("directional_rounding_utils.hpp")
    fallback = "volatile T observed=value; return observed;"
    Circuit(rounding).require("rounding_barrier", [fallback])

    for register, flags in (("x", ("__SSE2__",)), ("w", ("__aarch64__", "__ARM_NEON"))):
        Circuit(rounding, "__GNUC__=13", *flags).require("rounding_barrier", [
            'if constexpr(sizeof(T)<=sizeof(double))'
            f'{{__asm__ __volatile__("" : "+{register}"(value));return value;}}',
            fallback,
        ], ordered=True)


def grid_circuit():
    circuit = Circuit(sources.header("pow_impl.hpp"))
    circuit.require("pow_grid_eligible", [
        "x=base.uintval()",
        "y=exponent.uintval() & ~Bits::sign_mask",
        "low_bits=Bits::fraction_mask >> 13",
        "return x-Bits(T{0x1p-8}).uintval()<Bits(T{0x1p8}).uintval()-Bits(T{0x1p-8}).uintval()"
        "&& x!=Bits(T{1}).uintval() && y-Bits(T{0x1p-20}).uintval()<Bits(T{8}).uintval()-"
        "Bits(T{0x1p-20}).uintval() && (y & low_bits)!=0;",
    ], ordered=True)
    circuit.reject("0x1p-8", "0x1p-9")
    circuit.reject("Bits::fraction_mask >> 13", "Bits::fraction_mask >> 12")


def dispatch_circuit():
    path = sources.header("kernel.hpp", "__pow")
    circuit = Circuit(path)
    circuit.require("pow_gen", [
        "if constexpr(cpp::numeric_limits<T>::digits<=53 && !support::fp::has_excess_precision<double>)",
        "if(!support::is_constant_evaluated())",
        "if((Bits(exp).uintval()&(Bits::fraction_mask>>6))==0)"
        "quick=small_power::bounded(base,exp);"
        "else if constexpr(cpp::is_same_v<T,float>)quick=impl::internal::impl::bounded_powf(base,exp);"
        "else quick=static_cast<T>(impl::internal::impl::bounded_pow(static_cast<double>(base),"
        "static_cast<double>(exp)));",
        "if(quick!=0)return quick;",
    ], ordered=True)
    deterministic = Circuit(path, "CCM_CONFIG_DETERMINISTIC")
    body = function(deterministic.root, "pow_gen")
    calls = {identifier(call.child_by_field_name("function")) for call in find(body, "call_expression")}
    require(calls.isdisjoint({"bounded", "bounded_pow", "bounded_powf"}), "deterministic power dispatch")

    return circuit


def bindings():
    product_circuit()
    grid_circuit()
    circuit = dispatch_circuit()
    circuit.require("first_square", [
        "p=x*x; if constexpr(Wide) return {p,support::product_residual(x,x,-p)};",
    ], ordered=True)
    circuit.require("square", [
        "p=x.hi*x.hi; if constexpr(Wide) return {p,support::product_residual(x.hi,x.hi,"
        "-p)+(x.hi+x.hi)*x.lo};",
    ], ordered=True)
    circuit.require("multiply", [
        "p=x.hi*y; if constexpr(Wide) return {p,support::product_residual(x.hi,y,-p)+y*x.lo};",
    ], ordered=True)
    circuit.require("reciprocal", [
        "inv=1.0/x.hi; if constexpr(Wide) return {inv,inv*(support::product_residual(-x.hi,inv,"
        "1.0)-x.lo*inv)};",
    ], ordered=True)
    circuit.require("half_power", [
        "s=rt::sqrt_unchecked(x);",
        "err=support::product_residual(-s,s,x);",
        "if(inverse){const double q=1.0/support::fp::rounding_barrier(s);"
        "return {q,q*(support::product_residual(-q,s,1.0)-(0.5*q*q)*err)};}",
        "p=s*x; return {p,support::product_residual(s,x,-p)+(0.5*s)*err};",
        "return {inverse?1.0/support::fp::rounding_barrier(s):x*s,0.0};",
    ], ordered=True)
    circuit.require("round", [
        "mask=(1U<<28)-1;",
        "radius=extended?512:64;",
        "if(CCM_UNLIKELY(((bits+radius)&mask)<=2*radius)) return 0;",
        "if(CCM_UNLIKELY(p.lo==0)) return support::fenv::rounding_mode_is_round_to_nearest()?static_cast<T>(p.hi):T{};",
        "rad=DoubleBits::abs_value(p.hi)*(extended?0x1p-61:0x1p-65);",
        "const double a=p.hi+(p.lo-rad), b=p.hi+(p.lo+rad); return a==b?static_cast<T>(a):T{};",
    ], ordered=True)
    circuit.require("binary_power", [
        "if(y<Bits(T(1.5)).uintval()||y>Bits(T(64)).uintval()) return 0;",
        "shift=static_cast<int>(Bits::fraction_length)-eb.get_exponent()-1;",
        "if((y&((static_cast<typename Bits::storage_type>(1)<<shift)-1))!=0) return 0;",
        "a=wide?T(0x1p-8):T(0.5);",
        "b=wide?T(0x1p8):T(2);",
        "if(m-Bits(a).uintval()>Bits(b).uintval()-Bits(a).uintval()) {if constexpr(wide)return 0;"
        "else if(y>Bits(10.0F).uintval())return 0;}",
        "n=static_cast<unsigned>(eb.abs().get_val()*2);",
        "root=(n&1U)!=0; if(root&&base<0)return 0;",
        "mask=64;while(mask>(n>>1))mask>>=1;",
        "Pair p{x,0.0}; while((mask>>=1)!=0){p=square<wide>(p);if((mask&(n>>1))!=0)p=multiply<wide>(p,x);}",
        "if(root){const double s=rt::sqrt_unchecked(x);const double high=p.hi;p=multiply<wide>(p,s);"
        "if constexpr(wide)p.lo+=high*(0.5*support::product_residual(-s,s,x)/s);}",
        "if(eb.is_neg())p=reciprocal<wide>(p);return round<T,true>(p);",
    ], ordered=True)
    circuit.require("bounded", [
        "low=Bits(T(wide?0x1p-64:0x1p-8)).uintval();",
        "high=Bits(T(wide?0x1p64:0x1p8)).uintval();",
        "if(m-low>high-low)return 0;",
        "if(y==Bits(T(1)).uintval())return base;",
        "base=support::fp::rounding_barrier(base);",
        "const double x=static_cast<double>(base);",
        "if(y==Bits(T(2)).uintval())return base*base;",
        "if(y==Bits(T(-1)).uintval())return T(1)/base;",
        "if(y==Bits(T(0.5)).uintval()&&xbits==m)return rt::sqrt_unchecked(base);",
        "if(y==Bits(T(3)).uintval())return round<T>(multiply<wide>(first_square<wide>(x),x));",
        "if(y==Bits(T(4)).uintval())return round<T>(square<wide>(first_square<wide>(x)));",
        "if(y==Bits(T(10)).uintval())return round<T>(square<wide>(multiply<wide>(square<wide>(first_square<wide>(x)),x)));",
        "if(y==Bits(T(-2)).uintval())return round<T>(reciprocal<wide>(first_square<wide>(x)));",
        "if(y==Bits(T(-3)).uintval())return round<T>(reciprocal<wide>(multiply<wide>(first_square<wide>(x),x)));",
        "if((y==Bits(T(1.5)).uintval()||y==Bits(T(-0.5)).uintval())&&xbits==m)return "
        "round<T>(half_power<wide>(x,y==Bits(T(-0.5)).uintval()));",
        "return binary_power(base,exp);",
    ], ordered=True)

    for before, after in (
        ("support::product_residual(-x.hi, inv, 1.0)", "support::product_residual(x.hi, inv, 1.0)"),
        ("support::product_residual(-q, s, 1.0)", "support::product_residual(q, s, 1.0)"),
        ("0x1p-65", "0x1p-66"),
        ("0x1p-61", "0x1p-62"),
        ("0.5*q*q", "0.5*q*s"),
        ("1.0/support::fp::rounding_barrier(s)", "1.0/s"),
        ("inverse?1.0/support::fp::rounding_barrier(s):x*s", "inverse?1.0/s:x*s"),
    ):
        circuit.reject(before, after)

    circuit = Circuit(sources.header("powf_impl.hpp"))
    circuit.require("bounded_powf", [
        "const FloatBits base_bits(x);",
        "if(!pow_grid_eligible(base_bits, FloatBits(y)))return 0;",
        "fraction=base_bits.get_mantissa();",
        "i=fraction>>(FloatBits::fraction_length-7);",
        "m=FloatBits(fraction|FloatBits(1.0F).uintval()).get_val();",
        "e=base_bits.get_exponent();",
        "dx=static_cast<double>(m)*support::constants::RD[i]-1;",
        "p=pow_quintic<0,true>(dx,dx*dx,powf_log::COEFFS);",
        "s=e+support::constants::LOG2_R[i]+dx*p;",
        "bias=0x1.8p52;",
        "scaled=(static_cast<double>(y)*64.0)*s;",
        "offset=scaled+bias;",
        "k=offset-bias;",
        "t=scaled-k;",
        "h=DoubleBits(offset).uintval();",
        "hi=DoubleBits(support::constants::EXP2_MID1[static_cast<unsigned>(h)&63].hi).uintval()+((h&~cpp::uint64_t{63})<<46);",
        "v=pow_quintic<0,true>(t,t*t,POW_EXP2_COEFFS)*DoubleBits(hi).get_val();",
        "mask=(1U<<28)-1;",
        "b=static_cast<cpp::uint32_t>(DoubleBits(v).uintval());",
        "return ((b+8192)&mask)<=16384?0:static_cast<float>(v);",
    ], ordered=True)
    circuit.reject("FloatBits::fraction_length-7", "FloatBits::fraction_length-6")
    circuit.reject("scaled+bias", "scaled-bias")
    circuit.reject("8192", "4096")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sollya", action="store_true")
    bindings()
    tables(parser.parse_args().sollya)
    float_path()
    products()


if __name__ == "__main__":
    main()
