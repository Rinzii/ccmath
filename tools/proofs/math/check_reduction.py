#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Check integer remainder operations and certify trigonometric reduction."""
from fractions import Fraction as Q

from check_coefficients import array
from proof_sources import sources
from cpp_circuit import Circuit
from cpp_source import initializer, numbers, parse, scalar, value

EXTENDED = ("CCM_TYPES_HAS_INT128", "CCM_TYPES_LONG_DOUBLE_IS_FLOAT80")
X86 = (*EXTENDED, "CCMATH_HAS_SCALAR_SIMD", "CCMATH_HAS_SCALAR_SSE2", "CCMATH_HAS_SCALAR_X87", "CCM_CONFIG_HAS_FENV",
       "__GNUC__=13", "__SSE2__", "CCMATH_HAS_FENV_EXCEPTIONS",
       "__x86_64__", "__GCC_ASM_FLAG_OUTPUTS__", "CCMATH_HAS_SIMD_SSE2", "CCMATH_HAS_SIMD_AVX2",
       "CCMATH_HAS_SIMD_FMA3")
MSVC = ("CCMATH_COMPILER_MSVC", "_MSC_VER=1937", "CCMATH_HAS_SCALAR_SIMD", "CCMATH_HAS_SCALAR_SSE2", "CCM_CONFIG_HAS_FENV",
        "CCMATH_HAS_FENV_EXCEPTIONS")
WIN64 = (*MSVC, "CCM_TARGET_ARCH_X86_64")
WIN32 = (*MSVC, "CCM_TARGET_ARCH_X86_32", "_M_IX86")
NEON = ("CCMATH_HAS_SCALAR_SIMD", "CCMATH_HAS_SIMD_NEON64", "CCMATH_HAS_SCALAR_NEON64", "CCM_TARGET_ARCH_ARM64", "__aarch64__")


def require(test, description):
    if not test:
        raise ArithmeticError(description)


def atan_interval(reciprocal, scale):
    """Integer bounds on scale * atan(1/reciprocal) by alternating terms."""
    power = scale // reciprocal
    lower = upper = 0
    n = 1

    while power:
        term = power // n

        if n % 4 == 1:
            lower += term
            upper += term + 1
        else:
            lower -= term + 1
            upper -= term

        power //= reciprocal**2
        n += 2

    # The alternating tail is smaller than one unit.
    return lower - 1, upper + 1


def table_bounds(words):
    """Machin's identity encloses pi without using a floating-point library."""
    bits = (len(words) - 2) * 64
    scale = 1 << (bits + 32)
    a, b = atan_interval(5, scale)
    c, d = atan_interval(239, scale)
    low, high = 16*a - 4*d, 16*b - 4*c
    require(words[:2] == [0, 2], "incorrect padding or integer part")
    table = 0

    for word in words:
        table = (table << 64) | word

    target = (8 << bits) * scale
    require(table * high < target < (table + 1) * low, "incorrect digit of 8/pi")

    return table, bits, low, high, scale


def min_residue(m, scale, limit):
    """Lower bound for |n*m - k*scale| for 1 <= n <= limit and integral k."""

    # Adding a multiple of either column to the other preserves the Farey determinant.
    a = b = 1
    left, right = m, scale - m

    while a + b <= limit:
        require(min(left, right) > 0, "exact rational endpoint")

        if left >= right:
            steps = min(left // right, (limit - a) // b)
            a += steps * b
            left -= steps * right
        else:
            steps = min(right // left, (limit - b) // a)
            b += steps * a
            right -= steps * left

    require(left > 0 and right > 0 and b*left + a*right == scale, "bad bracket")
    require((a*m - left) % scale == (b*m + right) % scale == 0, "bad numerators")

    # Once a + b exceeds the limit, no admissible denominator separates these neighbors.
    return (left, a) if left <= right else (right, b)


def centering(table, bits, digits, divisor, width, start, last, count):
    scale = 1 << 320
    limit = (1 << digits) - 1
    margin = scale

    # Binary32 inputs are promoted exactly to binary64 before reduction.
    working = 53 if digits == 24 else digits
    guard = 128 if width == 128 else 192
    fraction = width - (6 if divisor == 32 else 4)
    words = (width + guard) // 64

    for exponent in range(start, last + 1):
        # Doubling the angle puts both integers and half-integers on the same grid.
        power = exponent - digits + divisor.bit_length() - 2
        shift = bits - 320 - power
        require(shift >= 0, "insufficient bits for the margin check")
        m = (table >> shift) & (scale - 1)

        # The omitted fraction is below one unit before multiplying by n.
        distance, witness = min_residue(m, scale, limit)
        lower = distance - limit

        if lower < margin:
            margin, arg, n = lower, exponent, witness

        offset = exponent + (72 if divisor == 32 else 70) if width == 128 else exponent + 123 - digits
        index, alignment = divmod(offset, 64)
        require(0 <= index and index + words <= count, "table window out of range")

        # Higher words drop out modulo 2^width.
        require(64*(index+words-2) - (guard-alignment) == power - 1 + fraction - (working-digits),
                "incorrect scale for the reduction window")
        require(words*64 - (guard-alignment) >= width, "high word could affect result")
        require(guard - alignment >= working + 12, "insufficient product guard")

    require(margin > 0, "undetermined margin")
    gap = margin.bit_length() - 1 - 321
    require(gap > 1-fraction, "truncation could change the chosen phase")
    require(1-fraction-gap <= -digits-5, "too few relative guard bits")
    normalize = digits - n.bit_length()
    places = (digits + 2)//4
    mantissa = ((n << normalize) - (1 << (digits-1))) << (4*places - digits + 1)
    print(f"near-boundary test 0x1.{mantissa:0{places}x}p0 * 2^{arg-normalize}")
    print(f"p={digits} divisor={divisor} exponents={last-start+1} "
          f"margin>=2^{gap} (minimum bound at e={arg}), relative error <2^{1-fraction-gap}")

    return gap, Q(2)**(1-fraction-gap)

EPS = Q(1, 2**52)  # maximum relative error of any IEEE mode for normal binary64


def binary64(x):
    return x.denominator & (x.denominator - 1) == 0 and abs(x.numerator).bit_length() <= 53


def near_reduction(data, low, high, divisor, maximum, delta, step, a, b):
    """Cancel the first four words of -pi/8 without losing the residual."""
    d, e, f = array(data, "MPI_NEAR", 3)
    last = int(maximum*divisor/low + Q(1, 2) + delta)
    require(last < 2**22 and divisor in (2, 32), "near reduction domain")
    require(all(binary64(w) for w in (d, e, f)), "near reduction literals")

    for w in (d, e):
        require(abs(w.numerator).bit_length() + 22 <= 53, "near reduction product")

    # Cancellation puts x, A, and B on the same 2^-65 grid.
    require((Q(1, 2)-delta)*low/8 > Q(1, 8), "input grid")
    require(all(2**65 % w.denominator == 0 for w in (a, b)), "coarse grid")
    require(3*last*abs(b)*2**65 < 2**53, "inexact R+C")

    # If h + D rounds, Sterbenz still gives an exact h - v.
    require(2**95 % d.denominator == 0 and
            3*last*abs(d)*2**95 < 2**53, "inexact second cancellation")

    # Truncating pi costs at most k units in the bound for k*pi.
    bits = 190
    unit = 2**bits
    p = int(low*unit)
    require(p < low*unit < high*unit < p+1 and last*(p+1) < 2**24*unit,
            "pi endpoints")
    gap = Q(1)

    for j in range(1, 24):
        top = 2**(j+1)*unit
        spacing = top >> 53
        limit = min(last, top//p)
        residue, _ = min_residue(p % spacing, spacing, limit)
        gap = min(gap, Q(residue-limit, min(top, limit*(p+1))))

    require(gap > Q(2)**-77, "insufficient separation from a multiple of pi")
    require(gap*low/divisor > Q(2)**-82, "near cancellation underflows")

    # Measure the remaining errors relative to x - k*pi/D.
    factor = 8/(gap*low)
    E, F = abs(e)*factor, abs(f)*factor
    trunc = max(abs(t/8 + a + b + d + e + f) for t in (low, high))*factor
    require(E < Q(2)**-19 and F < EPS/2 and trunc < EPS**2, "near coefficients")
    require(2**185 % (step*f).denominator == 0, "near grid")

    # The low word compensates for rounding h + D.
    ev = EPS*(1 + E + F + trunc)
    elow = EPS*ev
    low_size = ev + elow
    offset = F + trunc + ev
    eu = offset + EPS*(1 + offset)
    require(max(eu, ev+E+F+trunc) < Q(1, 4), "v-u not covered by Sterbenz")

    # E cancels before rounding since v - u is exact.
    left = ev + eu + F + trunc
    right = low_size + F*(1 + EPS)
    pair = elow + trunc + F*EPS + EPS*(left + right)*(2+EPS)
    require(eu < 4*EPS and (eu+pair)/(1-eu) < 8*EPS and pair < 20*EPS**2,
            "near reduction error")

    return eu, pair


def small_reduction(data, pi_low, pi_high, divisor, maximum):
    a, b, c = array(data, "MPI", 3)
    inverse = value(scalar(parse(data), "EIGHT_OVER_PI"))
    require(all(binary64(x) for x in (a, b, c, inverse)), "inexact literal")
    step = Q(8, divisor)
    inv = inverse / step

    # The index error includes rounding the product before selecting the nearest integer.
    delta = maximum * (max(abs(inv - divisor/p) for p in (pi_low, pi_high)) + inv*EPS)
    require(delta < Q(1, 2**28), "large error in reduction index")
    require(maximum * inv * (1 + EPS) + 1 < 2**22, "index outside exact range")

    for coefficient in (a, b):
        n = abs(coefficient.numerator)
        require((n // (n & -n)).bit_length() + 22 <= 53, "inexact product")

    # For nonzero k these bounds put x and -k*a*step within a factor of two.
    half = Q(1, 2)
    require(half*abs(a)*step < half/(inv*(1+EPS)), "Sterbenz lower")
    require((1+half)/(inv*(1-EPS)) < 2*abs(a)*step, "Sterbenz upper")

    # near_reduction handles cancellation when |R| < 2|C|.
    rho = abs(c/b)
    sigma = max(abs(p/8 + a + b + c) for p in (pi_low, pi_high)) / abs(b)
    require(b*c < 0 and (1-rho)*(1+EPS)**2 < 1, "correction can exceed |C|")

    # Opposite signs keep the correction within |R|/2 so R - u is exact.
    gamma2 = (1+EPS)**2 - 1
    eta = rho + gamma2 + EPS*(1 + rho + gamma2)

    # The exact angle has magnitude at least (1 - rho - sigma)|H|.
    whole = 1-rho-sigma
    require(whole > 0, "invalid relative bound")
    leading = (gamma2 + EPS*(1+rho+gamma2) + sigma) / whole
    residual = (gamma2*(eta+rho)+sigma) / whole
    near_high, near_pair = near_reduction(data, pi_low, pi_high, divisor, maximum, delta, step, a, b)
    leading = max(leading, near_high)
    residual = max(residual, near_pair)
    require(leading < 4*EPS, "inaccurate leading angle")
    require((leading + residual)/(1-leading) < 8*EPS, "large tail")
    size = (half+delta)*pi_high/divisor * (1+leading)
    require(size < pi_low/(2*divisor) + Q(1, 2**23), "outside fit interval")
    require(leading < Q(1, 2**50) and residual < Q(1, 2**80), "large reduction error")
    print(f"Small D={divisor} index <2^-28, relative angle error <2^-50 (high), <2^-80 (pair)")


def rounded(bound, error):
    """Absolute error of one operation, including gradual underflow."""
    require(bound + error < 2**1023, "intermediate overflow")

    return bound, error + EPS * max(bound + error, Q(1, 2**1022))


def product(x, y, addend=None):
    """(bound on exact value, absolute error) for product or FMA."""
    a, u = x
    b, v = y
    c, w = addend if addend else (0, 0)

    return rounded(a*b+c, a*v+b*u+u*v+w)


def finish_binary64(src, divisor, digits, pi_low, pi_high, gap, fixed_error):
    """Bound conversion of a centered 128-bit product to radians."""
    src.require("center_fraction", [
        "phase = (negative ? 0U-multiple : multiple) & (2*Divisor-1)",
        "if ((half_units & 1U) != 0) { fraction = Fixed{} - fraction; negative = !negative; }",
        "fraction &= support::mask_trailing_ones<Fixed, fraction_bits>();",
    ])
    src.require("finish_reduction", [
        "leading = support::countl_zero(fraction) - (Divisor == 32 ? 6 : 4)",
        "fraction <<= leading;",
        "Out::exponent_bias - leading",
        "signed_scale = negative ? -scale.get_val() : scale.get_val();",
        "r_hi = static_cast<T>(static_cast<cpp::uint32_t>(fraction >> (width-26)))"
        "*static_cast<T>(0x1p-26);",
        "r_lo = static_cast<T>(static_cast<cpp::uint64_t>(fraction >> (width-90)))"
        "*static_cast<T>(0x1p-90);",
        "if constexpr (cpp::numeric_limits<T>::digits > 64)",
        "pi_hi = static_cast<T>(0x1.921fb54p0L * (2.0L / Divisor));",
        "pi_lo = static_cast<T>(0x1.10b4611a62633145c06e0e68948127p-30L * (2.0L / Divisor));",
        "hi = r_hi * pi_hi;",
        "lo = r_hi*pi_lo + r_lo*(pi_hi+pi_lo);",
        "angle = support::fp::narrow_eval(hi+lo);",
        "y = angle*signed_scale;",
        "*tail = ((hi-angle)+lo)*signed_scale;",
    ])
    require(gap >= -63 and fixed_error < Q(1, 2), "centering")

    # Normalizing the fraction keeps the low word normal even with a 90-bit split.
    factor = Q(2, divisor)
    a = value("0x1.921fb54p0") * factor
    b = value("0x1.10b4611a62633145c06e0e68948127p-30") * factor

    # b may be rounded once in long double and once in double.
    b_error = b*((1+EPS)**2-1)
    require(a.numerator.bit_length()+26 <= 53, "exact high product")
    target = (pi_low/divisor, pi_high/divisor)
    split = max(abs(p-a-b) for p in target)

    # The low word can round again when converted from uint64_t.
    lo = (Q(2)**-26, Q(2)**-90 + EPS*Q(2)**-26)
    p_lo = (b, b_error)
    m1, e1 = product((1, 0), p_lo)
    m2, e2 = product(lo, rounded(a+b, b_error))
    m, e = rounded(m1+m2, e1+e2)
    require(m+e < a/4, "Sterbenz for hi-angle")

    # Sterbenz gives an exact hi - angle.
    angle_error = EPS*(a+m+e)
    tail_error = EPS*angle_error

    def relative(charge):
        return fixed_error + (1+fixed_error)*(split+e+charge)*2/target[0]

    leading = relative(angle_error)
    pair = relative(tail_error)
    require(leading < Q(2)**-50, "Payne-Hanek high")
    limit = -72 if digits == 24 else -57
    require(pair < Q(2)**limit, "Payne-Hanek pair")
    print(f"Converted p={digits} D={divisor} relative error <2^-50 (high), <2^{limit} (pair)")


def polynomial(data):
    coeffs = array(data, "POLY", 8)

    for fused in (False, True):
        def madd(x, y, z):
            if fused:
                return product(x, y, z)

            a, u = product(x, y)

            return rounded(a+z[0], u+z[1])

        z = rounded(Q(49088, 1000000)**2, 0)

        for lane in (0, 1):
            a, b, c, d = [(abs(v), 0) for v in coeffs[lane::2]]
            lo, hi = madd(z, b, a), madd(z, d, c)
            result = madd(product(z, z), hi, lo)

            # The reconstruction bound excludes the final sum.
            _, error = product(z, result)
            require(error < Q(1, 2**59), "evaluation error exceeds budget")
            print(f"lane={lane} fused={fused} absolute rounding error on z*P(z) <2^-59")


def remainder(source, win32, win64):
    """Keep the Lean natural-number model tied to the integer kernel."""
    source.require("reduce_classified", [
        "if ((a | b) < (Storage(2) << Bits::fraction_length))",
        "return reduce_tiny<Nearest>(xb,yb,quotient);",
        "return reduce_finite<Nearest>(xb,yb,quotient);",
    ])
    source.require("reduce_finite", [
        "if (gap < 0) { if constexpr (Nearest) { if (gap == -1 && nx.mantissa > ny.mantissa) {"
        "if (quotient != nullptr) { *quotient = nx.sign == ny.sign ? 1 : -1; }"
        "const auto distance = ny.mantissa - (nx.mantissa - ny.mantissa);"
        "const auto sign = nx.sign.is_neg() ? types::Sign::POS : types::Sign::NEG;"
        "return static_cast<T>(types::NormalizedFloat<T>(sign, nx.exponent, distance)); } } return xb.get_val(); }",
        "constexpr int retained = Nearest ? 3 : 0;",
        "chunk = (sizeof(UInt) == 8 ? 64 : Bits::storage_length) - Bits::fraction_length - 1 - retained;",
        "const UInt modulus = divisor << retained;",
        "r = shifted_residue<Bits::fraction_length + 1, retained>(r, modulus, gap);",
        "const auto nx = Normal::from_finite_nonzero(xb);"
        "const auto ny = Normal::from_finite_nonzero(yb);",
        "const int step = gap < chunk ? gap : chunk;",
        "r = (r << step) % modulus; gap -= step;",
        "const Storage residue = static_cast<Storage>(r);"
        "int q = static_cast<int>(residue / ny.mantissa); r = residue % ny.mantissa;",
        "const UInt distance = divisor - r;",
        "if (r > distance || (r == distance && (q & 1) != 0))",
        "r = distance; negative = !negative; q = (q + 1) & 7;",
        "else if (r >= divisor) { r -= divisor; }",
        "return r == 0 ? Bits::zero(sign).get_val() : static_cast<T>(types::NormalizedFloat<T>(sign, "
        "ny.exponent, static_cast<Storage>(r)));",
    ])
    source.require("reduce_tiny", [
        "Storage mag = a % b;",
        "const Storage q = a / b;",
        "const bool up = 2 * mag + (q & 1) > b;",
        "sign ^= Bits::sign_mask; mag = b - mag;",
        "return Bits(sign | mag).get_val();",
    ])
    source.require("remainder_kernel", [
        "constexpr UInt smallest = implicit_bit * (fraction + (Nearest ? 2 : 1));",
        "if (ax < ay) { if constexpr (Nearest) {if (ay < limit && ay - ax >= implicit_bit) {if (quotient != "
        "nullptr) *quotient = 0; return x; }if (ay - smallest >= limit - smallest) return "
        "reduce_large<Nearest>(x,y,quotient);if (quotient != nullptr) *quotient = xb.sign() == yb.sign() ? 1"
        " : -1;const UInt signed_y = ay | (xb.uintval() & Bits::sign_mask);return x - "
        "Bits(signed_y).get_val(); }else { if (CCM_UNLIKELY(ay > limit)) return "
        "reduce_large<Nearest>(x,y,quotient); return x; } }",
        "if (CCM_LIKELY(ax < limit && ay >= smallest))",
        "if constexpr (!Nearest && sizeof(T)==4) {if (CCM_UNLIKELY(ax - ay < implicit_bit / 4)) {if (ax == "
        "ay) return Bits(xb.uintval() & Bits::sign_mask).get_val();const UInt signed_y = ay | (xb.uintval() "
        "& Bits::sign_mask);return x - Bits(signed_y).get_val(); } }",
        "constexpr UInt word_gap = cpp::numeric_limits<Wide>::digits - fraction - 1;",
        "constexpr UInt max_gap = sizeof(UInt) == 8 ? 31 : word_gap;",
        "if (CCM_LIKELY(gap <= max_gap))",
        "const Wide mantissa = (ax & Bits::fraction_mask) | implicit_bit;",
        "const Wide numerator = mantissa << gap;",
        "const UInt divisor = (ay & Bits::fraction_mask) | implicit_bit;",
        "if (CCM_LIKELY(gap <= word_gap))",
        "residue = static_cast<UInt>(numerator % divisor);",
        "if constexpr (Nearest) q = numerator / divisor;",
        "const Wide guess = ((mantissa << 11) >> (31-gap)) / (divisor >> 20);",
        "const Wide diff = numerator - guess * divisor;",
        "const Wide over = diff >> 63;",
        "residue = diff + (divisor & (Wide(0)-over));",
        "q = guess - over;",
        "const bool round_up = residue * 2 + (q & 1) > divisor;",
        "value -= round_up ? static_cast<Int>(divisor) : 0;",
        "static_cast<int>((q + static_cast<UInt>(round_up)) & 7)",
        "if constexpr (!Nearest && sizeof(T)==4) { if(value==0) return Bits(xb.uintval() & Bits::sign_mask).get_val(); }",
        "((ay & Bits::exponent_mask) - implicit_bit * fraction) | (xb.uintval() & Bits::sign_mask)",
    ])
    source.require("shifted_residue", [
        "if (gap <= 64 - P) { return (r << gap) % modulus; }",
        "if (gap < bits && ((modulus >> gap) << gap) == modulus)",
        "return (r % (modulus >> gap)) << gap;",
        "return gap >= bits ? 0 : (r << gap) & (modulus - 1);",
        "const Word normalized = modulus << chunk;",
        "static_cast<Word>(~types::uint128_t{0} / normalized)",
        "const Word u = r << (chunk - 1);",
        "static_cast<Word>((types::uint128_t{u} * reciprocal) >> 64)",
        "const Word q = u + high;",
        "if (gap <= 63) { r = (r << gap) - (q >> (63 - gap)) * modulus; return r >= modulus ? r - modulus : "
        "r; }",
        "r = (r << 63) - q * modulus; gap -= 63;",
        "constexpr int discard = bits > 32 ? bits - 32 : 0;",
        "constexpr int shift = discard ? 28 : 62 - bits;",
        "const Word upper = (modulus >> discard) + (discard != 0);",
        "const Word inverse = (~Word{0} >> 1) / upper;",
        "while (gap > shift) { const Word q = ((r >> discard) * inverse) >> (63 - shift); r = (r << shift) -"
        " q * modulus; gap -= shift; }",
        "const Word q = ((r >> discard) * inverse) >> (63 - gap);",
        "r = (r << gap) - q * modulus; return r >= modulus ? r - modulus : r;",
    ])
    win32.require("remainder_kernel", [
        "UInt max_gap = sizeof(UInt) == 8 ? 31 : word_gap;"
        "if constexpr (sizeof(UInt) == 4) { if (!support::is_constant_evaluated()) max_gap = 31; }",
        "q = _udiv64((static_cast<cpp::uint64_t>(mantissa >> (32 - gap)) << 32) | numerator, divisor, &residue);",
    ])
    win32.require("shifted_residue", [
        "if constexpr (P == 24)",
        "if (!support::is_constant_evaluated())",
        "constexpr int chunk = 32 - bits;",
        "if ((den & (den - 1)) == 0) return gap >= bits ? 0 : (rem << gap) & (den - 1);",
        "const unsigned normalized = den << chunk;",
        "_udiv64(~(Word(normalized) << 32), normalized, &unused);",
        "const unsigned u = rem << (chunk - 1);"
        "const unsigned q = u + static_cast<unsigned>((Word(u)*reciprocal)>>32);",
        "if (gap <= 31) { rem = (rem << gap) - (q >> (31 - gap))*den;"
        "return rem >= den ? rem - den : rem; }",
        "rem = (rem << 31) - q * den; gap -= 31;",
    ])
    win64.require("remainder_kernel", [
        "UInt max_gap = word_gap; if (!support::is_constant_evaluated()) max_gap = 63;",
        "q = _udiv128(mantissa >> (64-gap), numerator, divisor, &rem);",
        "residue = static_cast<UInt>(rem);",
    ])
    win64.require("shifted_residue", [
        "_udiv128(~normalized, ~Word{0}, normalized, &unused)",
        "_umul128(u, reciprocal, &high);",
    ])

    for fraction, limit in ((23, 255), (52, 2047)):
        bit = 1 << fraction

        for exponent in range(limit):
            for tail in (0, bit-1):
                ay = exponent * bit + tail
                largest_ax = ay - bit

                if exponent == 0:
                    require(largest_ax < 0, "subnormal divisor entered zero-quotient path")
                    continue

                xe, xm = divmod(largest_ax, bit)
                x = (bit + xm) << (xe-1) if xe else xm
                y = (bit + tail) << (exponent-1)
                require(2*x <= y, "nonzero nearest quotient")

                if exponent >= 2:
                    require(2*x == y, "nearest-even midpoint")

    # The difference increases with the encoding gap on either side of the binade boundary.
    b = 1 << 23

    for d in (0,b//4-1):
        for j in (0,b-1,b-d-1,b-d):
            if 0 <= j < b:
                y = b+j
                x = y+d if j+d < b else 2*(j+d)
                require(y<=x<2*y and x-y<2*b, "short quotient")

    # At e >= 24 even a one-unit difference survives flush-to-zero.
    require(24-127-23 == -126, "minimum exact spacing")


def extended_remainder(source):
    """Connect the x87 instruction contract and modular powering to Remainder.lean."""
    source.require("divide_wide", [
        '__asm__("div{q} %4" : "=a"(discard), "=d"(r) : "a"(static_cast<Word>(value)),'
        '"d"(static_cast<Word>(value >> 64)), "r"(m) : "cc"); return r;',
    ])
    source.require("reduce_finite", [
        "const Storage residue = static_cast<Storage>(r);"
        "int q = static_cast<int>(residue / ny.mantissa); r = residue % ny.mantissa;"
        "const UInt distance = divisor - r;"
        "if (r > distance || (r == distance && (q & 1) != 0)) {"
        "r = distance; negative = !negative; q = (q + 1) & 7; }"
        "if (quotient != nullptr) { *quotient = nx.sign == ny.sign ? q : -q; }",
    ])
    source.require("reduce_finite", [
        "if constexpr (Bits::fraction_length == 63) { if (gap < retained) r <<= gap;else r = "
        "UInt(shifted_residue_64(static_cast<cpp::uint64_t>(r),static_cast<cpp::uint64_t>(divisor), "
        "gap-retained)) << retained; }",
    ])
    source.require("reduce_finite", [
        'while (gap > 0 && r != 0) { const int step = gap < chunk ? gap : chunk;'
        'r = (r << step) % modulus; gap -= step; }',
    ])
    source.require("reduce_large", [
        'return reduce_classified<Nearest>(support::fp::FPBits<T>(x),support::fp::FPBits<T>(y),quotient);',
    ])
    source.require("remainder_kernel", [
        'if constexpr (cpp::is_same_v<T, long double>) { if (!support::is_constant_evaluated())'
        'return x87_remainder<Nearest>(x, y, quotient); }',
    ])
    source.require("shifted_residue_64", [
        'if (!support::is_constant_evaluated()) return divide_wide(n, m);',
        'return static_cast<Word>(n % m);',
        'if (m == (Word{1} << 63)) return gap >= 63 ? 0 : (a << gap) & (m-1);'
        'if (a >= m) a -= m; if (a == 0) return 0;',
        'if (gap <= 512) { while (gap > 0) {'
        'const int step = gap < 64 ? gap : 64; a = reduce(Wide{a} << step); gap -= step; } return a; }',
        'unsigned shift = 0; while ((gap >> shift) >= 64) ++shift;'
        'Word factor = Word{1} << (gap >> shift);'
        'while (shift != 0) { --shift; factor = reduce(Wide{factor}*factor);'
        'if (((gap >> shift) & 1) != 0) factor = factor >= m-factor ? factor-(m-factor) : factor+factor; }'
        'return reduce(Wide{a}*factor);',
    ])
    source.require("x87_remainder", [
        "const Bits xb(x), yb(y);"
        "if (quotient != nullptr) return reduce_classified<Nearest>(xb, yb, quotient);"
        "const unsigned xe = xb.get_biased_exponent(), ye = yb.get_biased_exponent();"
        "const int gap = static_cast<int>(xe) - static_cast<int>(ye);",
        "if (CCM_LIKELY(xe < 0x7fffU && ye-65U < 0x7fffU-65 && gap < (Nearest ? 63 : 64) &&"
        "(static_cast<cpp::uint64_t>(xb.uintval() & yb.uintval()) >> 63) != 0)) {"
        "if (gap < (Nearest ? -1 : 0)) return x; long double r;"
        'if constexpr (Nearest) __asm__ __volatile__("fprem1" : "=t"(r) : "0"(x), "u"(y));'
        'else __asm__ __volatile__("fprem" : "=t"(r) : "0"(x), "u"(y)); return r; }'
        'return reduce_large<Nearest>(x,y,nullptr);',
    ])

    # Nearest rounding can subtract across the binade boundary just below the divisor.
    for ye in range(1 << 15):
        allowed = ((ye - 65) % 2**32 < 0x7fff - 65)
        require(allowed == (65 <= ye < 0x7fff), "x87 divisor guard")

        if allowed:
            require(ye-1-63 >= 1 and ye > 2, "possible x87 underflow")

    # Using 8*d preserves quotient parity and the low three bits across a carry.
    for d in (1 << 63, (1 << 63) + 1, (1 << 64) - 2, (1 << 64) - 1):
        for high in (0, 8, 1 << 60):
            for low in range(8):
                for rem in (0, d//2-1, d//2, d//2+1, d-1):
                    n = (high + low)*d + rem
                    q, r = divmod(n % (8*d), d)

                    if r > d-r or (r == d-r and q & 1):
                        r, q = r-d, (q+1) & 7

                    want = round(Q(n, d))
                    require(q == want % 8 and r == n-want*d, "extended quotient and residue")

    # The high word of (m - 1) * 2^64 is below m so the quotient fits in one word.
    B = 1 << 64
    require((B-2)*B < B*B and (B-1) << 3 < B*B, "wide reduction range")

    for gap in range(16383 - (-16445) + 1):
        if gap <= 512:
            require((gap + 63) // 64 <= 8, "chunk schedule")
            continue

        shift = 0

        while gap >> shift >= 64:
            shift += 1

        prefix = gap >> shift
        require(shift < 32 and 1 << prefix <= B // 2, "factor width")

        # Only m = 2^63 could equal the initial factor.
        while shift:
            shift -= 1
            prefix = 2*prefix + ((gap >> shift) & 1)

        require(prefix == gap, "power schedule")

    print("Checked all extended exponent gaps, status bits and integer widths")


def medium_bounds():
    """Prove the width and quotient preconditions used in Remainder.lean."""

    for precision, width in ((24, 32), (24, 64), (53, 64)):
        smallest_d = 1 << (precision-1)
        largest_x = 2 * smallest_d - 1

        for gap in range(width+1-precision, width):
            high = largest_x >> (width-gap)
            require(0 < gap < width and high < smallest_d, "double-word quotient overflow")
            require((largest_x << gap) // smallest_d + 1 < 1 << width, "increment overflow")

        require((largest_x << width) // smallest_d >= 1 << width, "missing shift boundary")

    # The three quotient bits require room for a residue modulo eight times the divisor.
    for precision, width in ((24, 32), (53, 64), (64, 128), (113, 128)):
        require(precision + 3 <= width, "retained quotient bits exceed storage")

    for gap in range(12, 32):
        # The first shift must preserve the high bits before we discard the low 20 bits.
        n = ((1 << 53) - 1) << gap
        d = 1 << 52
        require(n < d*(d >> 20), "highQuotient upper bound")
        require(11 - (31-gap) == gap-20 and 0 <= 31-gap < 64, "numerator shift")
        require(((1 << 53) - 1) << 11 < 1 << 64, "left shift lost high bits")
        require((1 << 53) - 1 < 1 << 63, "correctHigh sign bit")

    print("Checked upper-word division and corrected binary64 quotient bounds")


def reciprocal_bounds(bits, width=64):
    """Check the quotient error and machine widths for all moduli of this size."""
    base = 1 << width
    lo, hi = 1 << (bits - 1), (1 << bits) - 1
    require(2 * hi < base, "redundant residue overflows")

    # Normalizing D leaves one extra bit in floor((B^2 - 1)/D).
    scale = 1 << (width - bits)
    require(lo * scale == base // 2 and hi * scale < base, "normalization")
    require((base**2 - 1) // (lo * scale) < 2 * base, "high reciprocal")
    require((base**2 - 1) // (hi * scale) >= base, "low reciprocal")
    require(2 * hi * (base//2) < base**2 // scale, "wide numerator")

    # The top word of the dividend of _udiv64 or _udiv128 is ~D.
    require(base - 1 - lo * scale < lo * scale, "reciprocal divide overflow")
    require((2 * hi - 1) * scale // 2 < base, "shifted redundant input")

    # Rounding r down and m up costs at most 3*t/m since r/m < 2.
    discard = max(bits - 32, 0)
    t = 1 << discard
    shift = 28 if discard else 62 - bits
    truncation = Q(3 * t, lo) if discard else Q(0)
    inverse_error = Q((2 * hi - 1) // t, 1 << 63)
    require((truncation + inverse_error) * (1 << shift) < 1, "quotient error")

    # floor(r/t) < 2 * upper, upper * inverse <= 2^63 - 1.
    require(2 * ((1 << 63) - 1) < (1 << 64), "portable reciprocal product width")

    for m in (lo, lo + 1, lo + lo // 2, hi - 1, hi):
        normalized = m * scale
        v = (base**2 - 1) // normalized - base
        require(v == ((base - 1 - normalized) * base + base - 1) // normalized,
                "wide division high word")
        upper = (m >> discard) + int(discard != 0)
        inverse = ((1 << 63) - 1) // upper

        for r in (0, 1, m - 1, m, m + 1, 2 * m - 1):
            u = r * scale // 2
            require(u < normalized and u + u * v // base < base, "quotient word")

            for k in range(width):
                estimates = [(u + u * v // base) >> (width - 1 - k)]

                if width == 64 and k <= shift:
                    estimates.append(((r >> discard) * inverse) >> (63 - k))

                for q in estimates:
                    expected, residue = divmod(r << k, m)
                    provisional = ((r << k) - q * m) % base
                    require(0 <= expected - q <= 1, "quotient correction")
                    require(provisional < 2 * m and provisional % m == residue, "redundant residue")


def x86_quotient(source):
    """Certify the upper estimate used instead of 64-bit div on i386."""
    source.require("reduce_binary64_x86", [
        "_mm_srli_epi64(_mm_castpd_si128(a), 36)",
        "_mm_srli_epi64(_mm_castpd_si128(b), 36)",
        "const Half ex = hx >> 16, ey = hy >> 16;",
        "const Half shift = ex - ey;",
        "if (CCM_LIKELY(ey >= 53 && ex < 2046 && shift <= 14))",
        "constexpr Half bit = 1u << 16;",
        "const Half upper = ((hx & (bit - 1)) + bit + 1u) << shift;",
        "const Half lower = (hy & (bit - 1)) | bit;",
        "const int n = static_cast<int>(upper / lower);",
        "_mm_and_pd(b, _mm_castsi128_pd(_mm_set1_epi64x(-0x4000000LL)))",
        "_mm_sub_sd(_mm_sub_sd(a, _mm_mul_sd(q, high)), _mm_mul_sd(q, low))",
        "_mm_castsi128_pd(_mm_set1_epi32(-(n & 1)))",
        "_mm_or_pd(_mm_cmpgt_sd(mag, half), _mm_and_pd(odd, _mm_cmpeq_sd(mag, half)))",
        "_mm_sub_sd(t, _mm_and_pd(correct, _mm_or_pd(b, direction)))",
        "const int low_bits = (n + change) & 7;",
        "_mm_add_sd(t, _mm_and_pd(b, _mm_cmplt_sd(t, _mm_setzero_pd())))",
        "_mm_andnot_pd(_mm_cmpeq_sd(r, _mm_setzero_pd()), r)",
        "if (ex < ey && ey > (Nearest ? 53u : 1u) && ey < 2047)",
        "if (ex + 1 == ey && _mm_comigt_sd(a, _mm_mul_sd(b, _mm_set_sd(.5))))",
    ])

    # The leading 17 bits overestimate the quotient by less than one.
    for k in range(15):
        require(3 * (1 << k) < 1 << 16, "i386 quotient error")
        require(1 << (17 + k) < 1 << 32, "i386 numerator")
        require(1 << (1 + k) <= 1 << 25, "i386 split multiplier")

        # The upper estimate can reach 2^(k+1).
        require(53 - 52 >= 1 and (2045-k)+1+k+1 <= 2047, "i386 exponent bounds")


def packed_binary32(source):
    """Guard rotation, two radix-4096 steps and nearest-even selection."""
    source.require("reduction_residual", [
        "if constexpr (Fused) return fused_residual(a, b, q); else return split_residual(a, b, q, n...);",
    ])
    source.require("finite_reduction", [
        "auto r = reduction_residual<Fused>(a,b,q,n);",
        "_mm256_or_si256(_mm256_castps_si256(_mm256_xor_ps(vx,vy)),_mm256_set1_epi32(1))",
        "_mm256_sign_epi32(bits, signs)",
    ])
    source.require("fused_residual", [
        "_mm256_fnmadd_ps(q,b,a)",
    ])
    source.require("reduce_sse2", [
        "_mm_movemask_ps(_mm_castsi128_ps(_mm_sub_epi32(_mm_set1_epi32((12 << 23)-1),diff)))",
        "_mm_srai_epi32(_mm_castps_si128(_mm_xor_ps(vx, vy)), 31)",
        "_mm_sub_epi32(_mm_xor_si128(bits, signs), signs)",
    ])
    source.require("split_residual", [
        "_mm256_movemask_ps(_mm256_cmp_ps(q, _mm256_set1_ps(4096.f), _CMP_GE_OQ))",
    ])
    source.require(None, [
        "y_offset = (256 - (127 - 32)) << 23;",
        "y_last = INT32_MIN + ((32 + 80) << 23) - 1;",
        "ratio_offset = (256 - 90) << 23;",
        "ratio_last = INT32_MIN + ((90 + 23) << 23) - 1;",
    ])

    # Adding the offset modulo 2^32 preserves the interval length.
    unit, sign = 1 << 23, 1 << 31

    for left, right, rotation in ((127 - 32, 127 + 80, 256 - 95),
                                  (-90, 23, -(256 - 90))):
        width = (right - left) * unit
        require(-sign <= left * unit < right * unit <= sign, "guard domain")
        require((left + rotation) * unit % (2 * sign) == sign and
                0 < width < sign, "signed interval rotation")

    # A 25-bit intermediate is even since both the dividend and the high product are even in units of ulp(Y).
    radix = 1 << 12
    limit = 1 << 23

    for scale, digit in ((radix, limit // radix), (1, radix - 1)):
        require(0 < digit < radix and digit * scale <= limit, "digit width")
        require(digit * (radix - 1) < 2 * unit, "both exact products")
        require((2 * unit - 1) + digit * (radix - 1) < 4 * unit
                and radix % 2 == 0, "aligned first difference")
        require(-32 - 23 >= -126 and 80 + (digit * scale).bit_length() <= 127,
                "nonzero products and differences are normal")

    # The comparison is monotone so only the neighbors of the tie can change the result.
    require((127 - 32 - 1) * unit > 0 and (127 + 80) * unit < sign,
            "half and next residual fit")

    for n in range(16):
        for step in (-1, 0, 1):
            up = step + (n & 1) > 0
            require(up == (step > 0 or step == 0 and n % 2 == 1), "tie parity")
            mask = -int(up)
            require(((n - mask) & 7) == (n + int(up)) % 8, "quotient correction")

    for x, z, den in (("_mm", 128, "denominator"), ("_mm256", 256, "b")):
        box = "reduce_sse2" if z == 128 else "outside_reduction_box"
        residual = "reduce_sse2" if z == 128 else "split_residual"
        source.require(box, [
            f"{x}_cmpgt_epi32({x}_add_epi32({den},{x}_set1_epi32(reduction_box32::y_offset)),"
            f"{x}_set1_epi32(reduction_box32::y_last))",
            f"{x}_cmpgt_epi32({x}_sub_epi32(diff,{x}_set1_epi32(reduction_box32::ratio_offset)),"
            f"{x}_set1_epi32(reduction_box32::ratio_last))",
        ])
        source.require(residual, [
            f"high={x}_and_ps(b,{x}_castsi{z}_ps({x}_set1_epi32(-4096)))",
            f"low={x}_sub_ps(b,high)",
            f"upper={x}_cvtepi32_ps({x}_and_si{z}(n,{x}_set1_epi32(-4096)))",
            f"a={x}_sub_ps({x}_sub_ps(a,{x}_mul_ps(upper,high)),{x}_mul_ps(upper,low))",
            f"q={x}_sub_ps(q,upper)",
            f"{x}_sub_ps({x}_sub_ps(a,{x}_mul_ps(q,high)),{x}_mul_ps(q,low))",
        ])

    source.require("reduce_sse2", [
        "_mm_movemask_ps(_mm_castsi128_ps(_mm_or_si128(bad_y,bad_ratio)))",
        "n=_mm_cvttps_epi32(_mm_div_ps(a,b))",
        "q=_mm_cvtepi32_ps(n)",
        "odd=_mm_and_si128(n,_mm_set1_epi32(1))",
        "half=_mm_sub_epi32(_mm_castps_si128(b),_mm_set1_epi32(1<<23))",
        "increment=_mm_cmpgt_epi32(_mm_add_epi32(_mm_castps_si128(r),odd),half)",
        "r=_mm_sub_ps(r,_mm_and_ps(_mm_castsi128_ps(increment),b))",
        "bits=_mm_and_si128(_mm_sub_epi32(n,increment),_mm_set1_epi32(7))",
        "store_unaligned(out,_mm_xor_ps(_mm_and_ps(vx,sign),r))",
    ])
    source.require("outside_reduction_box", [
        "return _mm256_or_si256(bad_y,bad_ratio);",
    ])
    source.require("finite_reduction", [
        "n=_mm256_cvttps_epi32(q)",
        "bits=_mm256_and_si256(_mm256_sub_epi32(n,_mm256_castps_si256(up)),_mm256_set1_epi32(7))",
        "return _mm256_xor_ps(_mm256_and_ps(vx,_mm256_set1_ps(-0.f)),r);",
    ])


def bypass_reduction(source):
    """Zero quotients, odd tie thresholds and repaired AVX2 lanes."""
    source.require("zero_prefix_sse2", [
        "constexpr int unit=sizeof(T)==4?(1<<23):(1<<20);"
        "constexpr int maximum=sizeof(T)==4?(255<<23):(2047<<20);",
    ])
    source.require("mixed_reduction", [
        "nan_x=magnitude_greater<T>(a,infinity);",
        "nan_y=magnitude_greater<T>(b,infinity);",
        "payload=_mm256_blendv_epi8(vy,vx,nan_x);",
        "sx=_mm256_and_si256(nan_x,magnitude_equal<T>(_mm256_and_si256(a,quiet),zero));",
        "sy=_mm256_and_si256(nan_y,magnitude_equal<T>(_mm256_and_si256(b,quiet),zero));",
        "domain=_mm256_andnot_si256(nan,_mm256_or_si256(magnitude_equal<T>(a,infinity),magnitude_equal<T>(b,zero)));",
        "domain_nan=single?_mm256_set1_epi32(-0x00400000):_mm256_set1_epi64x(-0x0008000000000000LL);",
        "exceptional=_mm256_blendv_epi8(domain_nan,_mm256_or_si256(quiet,payload),nan);",
        "min=single?_mm256_set1_epi32(0x00ffffff):_mm256_set1_epi64x(0x001fffffffffffffLL);",
        "limit=single?_mm256_sub_epi32(b,_mm256_set1_epi32(0x007fffff)):"
        "_mm256_sub_epi64(b,_mm256_set1_epi64x(0x000fffffffffffffLL));",
        "_mm256_and_si256(magnitude_greater<T>(b,min),magnitude_greater<T>(limit,a))",
        "clean_x=_mm256_andnot_si256(bad,a);",
        "result=_mm256_blendv_epi8(regular,result,bad);",
        "unresolved=_mm256_andnot_si256(done,bad);",
        "store=_mm256_xor_si256(unresolved,_mm256_set1_epi32(-1));",
        "pending&=pending-1;",
    ])

    for x, width in (("_mm",128), ("_mm256",256)):
        prefix = "zero_prefix_sse2" if width == 128 else "zero_prefix_avx2"
        source.require(prefix, [
            f"{x}_cmpgt_epi32({x}_add_epi32(b,{x}_set1_epi32(INT32_MAX-2*unit+1)),"
            f"{x}_set1_epi32(INT32_MIN+maximum-2*unit-1))",
            f"{x}_andnot_si{width}(outside,adjusted)",
        ])

        for f, lane, suffix, one in ((23,32,"32","1"), (52,64,"64x","1LL")):
            source.require(prefix, [
                f"const auto diff={x}_sub_epi{lane}(a,b);"
                f"const auto adjusted=Nearest?{x}_add_epi{lane}(diff,{x}_set1_epi{suffix}(({one}<<{f})-1)):diff;",
            ])

    for fp, one in (("ps","1.f"), ("pd","1.")):
        source.require("mixed_reduction", [
            f"clean_y=_mm256_blendv_{fp}(_mm256_castsi256_{fp}(b),_mm256_set1_{fp}({one}),"
            f"_mm256_castsi256_{fp}(bad));",
            f"_mm256_maskstore_{fp}(out,store,_mm256_castsi256_{fp}(result))",
        ])

    for f, bits in ((23,32),(52,64)):
        sign, unit = 1 << (bits-1), 1 << f
        inf = sign-unit

        # Rotating the interval excludes subnormal halves and nonfinite divisors.
        shift = bits-32
        require((2*unit) % (1 << shift) == inf % (1 << shift) == 0,
                "prefix endpoints")
        require(-sign <= -(inf-1) and (sign-1)-2*unit+unit-1 < sign, "prefix signed difference")

        for b in (0, unit, 2*unit-1, 2*unit, 2*unit+1, inf-1, inf, inf+1, sign-1):
            word = b >> shift
            offset = (word - (2*unit >> shift)) % (1 << 32)
            require((offset < ((inf - 2*unit) >> shift)) == (2*unit <= b < inf),
                    "zero quotient divisor guard")

            if 2*unit <= b < inf:
                for delta in (-1,0,1):
                    a = b - unit + delta
                    require((a-b+unit-1 < 0) == (delta <= 0), "zero quotient tie")

        # Using the predecessor of half changes the comparison only at the tie.
        lower = (127-32-1 if f == 23 else 1023-256-1) * unit
        require(lower-1 >= unit and lower+1 < inf, "odd quotient predecessor")

        for odd in (0,1):
            for step in (-1,0,1):
                require((lower+step > lower-odd) == (step > 0 or step == 0 and odd == 1),
                        "odd quotient tie")


def packed_remainder(source):
    """Bind the SSE2 and AVX2 exactness argument to their respective guards."""
    bypass_reduction(source)

    # Scaling a normal y by 2^k shifts its encoding by k exponent units.
    for f, bias, low, high, lower, upper in (
            (23, 127, 32, 80, 90, 23), (52, 1023, 256, 512, 700, 30)):
        p = f + 1
        unit = 1 << f
        sign = 2 * (bias + 1) * unit
        require(-low - max(lower, f) >= 1 - bias, "normal lower guard")
        require(high + upper < bias, "normal upper guard")
        require(lower <= bias - 1, "quotient minimum")
        require(0 < (bias - low - lower) * unit <
                (bias + high + upper) * unit < sign, "signed difference")

        # Rounding a positive ratio toward zero can only lower the candidate quotient.
        require(upper <= p - 1 and upper < 31, "packed quotient width")
        require(2 * unit - 1 < 1 << p, "packed residual width")
        fp, bits, setlane, one = ("ps",32,"32","1") if f == 23 else ("pd",64,"64x","1LL")
        source.require("finite_reduction", [
            "constexpr int rounding=(Nearest?_MM_FROUND_TO_NEAREST_INT:_MM_FROUND_TO_ZERO)|_MM_FROUND_NO_EXC;"
            f"const auto q=_mm256_round_{fp}(_mm256_div_{fp}(a,b),rounding);",
            f"const auto half=_mm256_castsi256_{fp}(_mm256_sub_epi{bits}("
            f"_mm256_cast{fp}_si256(b),_mm256_set1_epi{setlane}({one}<<{f})));"
            f"const auto up=_mm256_cmp_{fp}(r,half,_CMP_GT_OQ);"
            f"r=_mm256_sub_{fp}(r,_mm256_and_{fp}(up,b));",
        ])
        source.require("fused_residual", [
            f"_mm256_fnmadd_{fp}(q,b,a)",
        ])

        if f == 23:
            packed_binary32(source)
            continue

        # Both bounds have zero low words so SSE2 only needs the high word after the borrow.
        for bound in (25,30):
            for lo, hi, turn in ((bias-low,bias+high,2048-(bias-low)),
                                 (-lower,bound,-(2048-lower))):
                require((lo+turn)*unit % (2*sign) == sign and
                        0 < (hi-lo)*unit < sign and unit % 2**32 == 0, "binary64 rotation")

        source.require("reduce_sse2", [
            "diff=_mm_sub_epi64(a,b)",
            "_mm_cmpgt_epi32(_mm_add_epi32(b,_mm_set1_epi32((2048-(1023-256))<<20)),"
            "_mm_set1_epi32(INT32_MIN+((256+512)<<20)-1))",
            "_mm_cmpgt_epi32(_mm_sub_epi32(diff,_mm_set1_epi32((2048-700)<<20)),"
            "_mm_set1_epi32(INT32_MIN+((700+25)<<20)-1))",
            "_mm_movemask_pd(_mm_castsi128_pd(_mm_or_si128(low,high)))",
        ])
        source.require("outside_reduction_box", [
            "diff=_mm256_sub_epi64(_mm256_castpd_si256(x),b)",
            "_mm256_cmpgt_epi64(_mm256_add_epi64(b,_mm256_set1_epi64x((2048LL-(1023-256))<<52)),"
            "_mm256_set1_epi64x(INT64_MIN+((256LL+512)<<52)-1))",
            "_mm256_cmpgt_epi64(_mm256_sub_epi64(diff,_mm256_set1_epi64x((2048LL-700)<<52)),"
            "_mm256_set1_epi64x(INT64_MIN+((700LL+(Fused?30:25))<<52)-1))",
            "return _mm256_or_si256(low,high);",
        ])
        source.require("finite_reduction", [
            "const auto dq=_mm256_and_pd(up,_mm256_set1_pd(1.0));",
            "_mm256_cvttpd_epi32(_mm256_xor_pd(qsign,_mm256_add_pd(q,dq)))",
            "_mm_and_si128(_mm_abs_epi32(n),_mm_set1_epi32(7))",
            "_mm_sign_epi32(low,n)",
            "return _mm256_xor_pd(r,xsign);",
        ])

    # Splitting the divisor into 27 and 26 bits keeps both products exact without FMA.
    require(27 + 26 <= 53 and 26 + 26 <= 53, "split products")
    require((1 << 53) + (1 << 25) * ((1 << 26) - 1) < 1 << 54,
            "first difference width")
    source.require("cold_block", [
        "if ((a | b) < (U(2) << Bits::fraction_length) && b != 0)"
        "{ out[j] = impl::reduce_tiny<Nearest>(xb, yb, Quotient ? q+j : nullptr); continue; }",
        "if (xb.is_signaling_nan() || yb.is_signaling_nan()) report |= 256;",
        "const auto src = xb.is_nan() ? xb : yb;"
        "out[j] = Bits::quiet_nan(src.sign(), src.get_mantissa()).get_val();",
        "report |= 1; out[j] = Bits::quiet_nan(types::Sign::NEG).get_val();",
    ])
    source.require("finite_reduction", [
        "auto r = reduction_residual<Fused>(a,b,q);",
    ])
    source.require("packed_remainders", [
        "if ((original & _MM_MASK_MASK) != _MM_MASK_MASK) return 0;",
        "i=zero_prefix_sse2<Nearest,Quotient>(x,y,out,q,end);",
        "if(i==end)return end; _mm_setcsr((Wide?original:_mm_getcsr())|_MM_ROUND_TOWARD_ZERO);",
        "constexpr unsigned keep = _MM_EXCEPT_MASK & ~static_cast<unsigned>(_MM_EXCEPT_INEXACT);",
        "if (report) { if (report & 255) support::fenv::set_errno_if_required(EDOM);"
        "support::fenv::raise_except_if_required(CCM_FE_INVALID); }",
        "_mm_setcsr(original | (_mm_getcsr() & keep));",
    ])
    source.require("reduce_pair", [
        "_mm_cvttpd_epi32(_mm_div_pd(a, b))",
        "_mm_cvtepi32_pd(n)",
        "_mm_and_pd(b, _mm_castsi128_pd(_mm_set1_epi64x(-0x4000000LL)))",
        "_mm_sub_pd(b, high)",
        "_mm_sub_pd(_mm_sub_pd(a, _mm_mul_pd(q, high)), _mm_mul_pd(q, low))",
        "const auto odd=_mm_and_si128(_mm_unpacklo_epi32(n,n),_mm_set1_epi64x(1));"
        "const auto half=_mm_castsi128_pd(_mm_sub_epi64(_mm_sub_epi64(_mm_castpd_si128(b),"
        "_mm_set1_epi64x(1LL<<52)),odd));const auto increment=_mm_cmpgt_pd(r,half);",
        "_mm_sub_pd(r, _mm_and_pd(increment, b))",
        "_mm_and_si128(_mm_sub_epi32(n, change), _mm_set1_epi32(7))",
    ])
    source.require("split_residual", [
        "_mm256_and_pd(b, _mm256_castsi256_pd(_mm256_set1_epi64x(-0x4000000LL)))",
        "_mm256_sub_pd(_mm256_sub_pd(a, _mm256_mul_pd(q, high)), _mm256_mul_pd(q, low))",
    ])


def check_remainder():
    path = sources.header("fmod_impl.hpp")
    source = Circuit(path, *X86)
    win32 = Circuit(path, *WIN32)
    win64 = Circuit(path, *WIN64)
    remainder(source, win32, win64)
    extended_remainder(source)

    for before, after in (
        ("ye - 65U", "ye - 64U"),
        ("gap < 64", "gap <= 64"),
        ("gap < (Nearest ? 63 : 64)", "gap < 64"),
        ("return reduce_classified<Nearest>(xb, yb, quotient);", "return reduce_classified<Nearest>(xb, yb, nullptr);"),
        ("value >> 64", "value >> 63"),
        ("nx.sign == ny.sign ? q : -q", "nx.sign != ny.sign ? q : -q"),
        ("(q + 1) & 7", "(q + 1) & 3"),
        ("gap - retained", "gap + retained"),
        ("factor >= m - factor", "factor > m - factor"),
        ("gap >> shift", "gap >> (shift + 1)"),
        ("gap > 0 && r != 0", "gap > 0 && r != 1"),
    ):
        source.reject(before, after)

    medium_bounds()

    for before, after in (
        ("divisor >> 20", "divisor >> 21"),
        ("guess - over", "guess + over"),
        ("ay < limit && ay - ax >= implicit_bit", "ay - ax >= implicit_bit"),
        ("ay - ax >= implicit_bit", "ay - ax > implicit_bit"),
        ("xb.sign() == yb.sign() ? 1 : -1", "xb.sign() != yb.sign() ? 1 : -1"),
        ("ax - ay < implicit_bit / 4", "ax - ay < 2 * implicit_bit"),
        ("x - Bits(signed_y).get_val()", "x + Bits(signed_y).get_val()"),
        ("Bits(xb.uintval() & Bits::sign_mask).get_val()", "Bits(0u).get_val()"),
        ("reduce_tiny<Nearest>(xb, yb, quotient)", "reduce_tiny<Nearest>(yb, xb, quotient)"),
        ("ay > limit", "ay > limit+1"),
        ("ay >= smallest", "ay >= smallest-1"),
        ("!Nearest && sizeof(T) == 4", "Nearest && sizeof(T) == 4"),
        ("reduce_finite<Nearest>(xb, yb, quotient)", "reduce_finite<Nearest>(yb, xb, quotient)"),
        ("Normal::from_finite_nonzero(yb)", "Normal(yb)"),
        ("fraction + (Nearest ? 2 : 1)", "fraction + 1"),
        ("ny.mantissa - (nx.mantissa - ny.mantissa)", "ny.mantissa + (nx.mantissa - ny.mantissa)"),
        ("residue * 2 + (q & 1)", "residue * 2 + 1"),
        ("q >> (63 - gap)", "q >> (62 - gap)"),
    ):
        source.reject(before, after)

    for before, after in (
        ("max_gap = 31", "max_gap = 32"),
        ("mantissa >> (32 - gap)", "mantissa >> (33 - gap)"),
        ("q >> (31 - gap)", "q >> (32 - gap)"),
        ("rem << (chunk - 1)", "rem << chunk"),
        ("gap -= 31", "gap -= 32"),
    ):
        win32.reject(before, after)

    win64.reject("max_gap = 63", "max_gap = 64")

    x86_quotient(win32)
    win32.reject("shift <= 14", "shift <= 15")
    win32.reject("ex < 2046", "ex < 2047")

    memory = Circuit(sources.header("cstring.hpp"), *X86, "CCM_BUILTIN___builtin_memcpy")
    memory.require("memcpy", ["return __builtin_memcpy(destination, source, count);"])

    unaligned = Circuit(sources.header("unaligned.hpp"), *X86)
    unaligned.require("store_unaligned", [
        "cpp::memcpy(destination, &value, sizeof(value));",
    ])

    packed = Circuit(sources.header("packed.hpp", "__fmod"), *X86)
    packed_remainder(packed)

    for before, after in (
        ("700 + 25", "700 + 28"),
        ("Wide ? original : _mm_getcsr()", "original"),
        ("report |= 256", "report |= 0"),
        ("Fused ? 30 : 25", "Fused ? 30 : 26"),
        ("INT32_MAX - 2 * unit", "INT32_MAX - unit"),
        ("0x001fffffffffffffLL", "0x000fffffffffffffLL"),
        ("_mm_cmpgt_pd(r, half)", "_mm_cmpge_pd(r, half)"),
        ("_mm256_andnot_si256(bad, a)", "_mm256_and_si256(bad, a)"),
        ("_mm256_blendv_epi8(vy, vx, nan_x)", "_mm256_blendv_epi8(vx, vy, nan_x)"),
        ("_mm256_maskstore_pd(out, store, _mm256_castsi256_pd(result))", "_mm256_maskstore_pd(out, bad, _mm256_castsi256_pd(result))"),
        ("_CMP_GT_OQ", "_CMP_GE_OQ"),
        ("-0x4000000LL", "-0x1000000LL"),
        ("-4096", "-8192"),
        ("(12 << 23)", "(13 << 23)"),
        ("(90 + 23)", "(90 + 24)"),
        ("_mm256_sub_epi32(n, _mm256_castps_si256(up))", "_mm256_add_epi32(n, _mm256_castps_si256(up))"),
        ("_mm_add_epi32(_mm_castps_si128(r), odd)", "_mm_castps_si128(r)"),
        ("fused_residual(a,b,q)", "fused_residual(a,q,b)"),
        ("split_residual(a,b,q,n...)", "split_residual(a,q,b,n...)"),
    ):
        packed.reject(before, after)

    for p, width, exponent_bits in ((24, 32, 8), (53, 64, 11)):
        for retained in (0, 3):
            reciprocal_bounds(p + retained)

            if p == 24:
                reciprocal_bounds(p + retained, 32)

        if p == 24:
            require(((1 << p) - 1) << 40 < 1 << 64, "widened single numerator")

        one = 1 << (p - 1)
        smallest = p * one
        require(smallest - (p - 1) * one == one, "scale at lower boundary")

        # The spacing just below the divisor must also survive flush-to-zero.
        nearest = (p + 1) * one
        require(nearest - one - (p - 1) * one == one, "adjacent binade spacing")
        require(2 * one - 1 <= (1 << (width - 1)) - 1, "signed residue too large")
        require((2 * one - 1) << (width - p) < 1 << width, "numerator too large")
        require((2 * one - 1) << (width - p + 1) >= 1 << width, "gap limit too small")
        require(one << exponent_bits == 1 << (width - 1), "unexpected exponent layout")


def subnormal_root(source, policy, neon, win32, win64):
    """Check rescaling at every possible normal binade of sqrt(m * 2^-f)."""
    policy.require("sqrt_exceptional", [
        "if (bits==Bits::inf()) return num; if(bits.is_zero())return num;"
        "if(bits.is_nan())return support::fp::nan_from_inputs(num);",
    ])
    policy.require("sqrt_rt", [
        "constexpr unsigned shift=sizeof(T)==4?23:20;"
        "constexpr unsigned low=1U<<shift;"
        "constexpr unsigned high=(sizeof(T)==4?255U:2047U)<<shift;"
        "const auto w=static_cast<unsigned>(bits.uintval()>>(sizeof(T)==4?0:32));",
        "if (w-low < high-low){return sqrt_unchecked(num);}"
        "if(w<low && bits.uintval()!=0){"
        "return use_native_math()?ScalarMath<T>::sqrt_subnormal(scalar_input(num)):gen::sqrt_gen(num);}"
        "return sqrt_exceptional(num);",
        'unsigned short control; __asm__ __volatile__("fnstcw %0":"=m"(control), "+t"(num));'
        'if ((control & 0x303U)==0x303U){bool nonnegative;'
        '__asm__ __volatile__("fucomi {%2, %1|%1, %2}":"=@ccae"(nonnegative):"t"(num),"u"(0.0L));'
        'if(nonnegative)return x87_root(num);}',
        "const unsigned word=static_cast<unsigned>(bits.uintval()>>64);"
        "if(CCM_UNLIKELY(word>=0x7fffU))return sqrt_exceptional(num);"
        "if(CCM_UNLIKELY(word!=0 && !bits.get_implicit_bit()))return sqrt_exceptional(num);"
        "return sqrt_unchecked(num);",
    ])
    policy.require("sqrt_unchecked", [
        "if constexpr (ScalarMath<T>::available){"
        "if(!use_native_math()){return gen::sqrt_gen(num);}"
        "return ScalarMath<T>::sqrt(scalar_input(num));}",
    ])
    policy.require("sqrt_unchecked", [
        'unsigned short control; __asm__ __volatile__("fnstcw %0":"=m"(control));'
        'if(CCM_UNLIKELY((control & 0x302U)!=0x302U)) return sqrt_extended_fallback(num);'
        'return x87_root(num);',
    ])
    policy.require("x87_root", [
        'long double root; __asm__ __volatile__("fsqrt":"=t"(root):"0"(num));return root;',
    ])
    win32.require("sqrt_rt", [
        "if (CCM_UNLIKELY(w-low >= high-low)){"
        "if (w>=low)return sqrt_exceptional(num);"
        "if(bits.uintval()==0)return num;"
        "return ScalarMath<T>::sqrt_subnormal(scalar_input(num));}"
        "return sqrt_unchecked(num);",
    ])

    # With DAZ enabled the comparison sees zero but the original word still gives us the sign.
    win64.require("sqrt_rt", [
        "if(ScalarMath<T>::below_min_normal(scalar_input(num))){"
        "if(bits.uintval()<Bits::min_normal().uintval()){"
        "if(bits.uintval()==0)return num;"
        "return ScalarMath<T>::sqrt_subnormal(scalar_input(num));}"
        "if(bits.uintval()==Bits::sign_mask)return num;"
        "return support::fp::domain_error(sqrt_domain_nan<T>(),types::Sign::POS);"
        "}return sqrt_unchecked(num);",
    ])

    # The x87 instruction requires full precision and a masked denormal exception here.
    for word in range(65536):
        require(((word & 0x302) == 0x302) == (((word >> 8) & 3) == 3 and word & 2 != 0),
                "x87 control")
        require(((word & 0x303) == 0x303) == (((word >> 8) & 3) == 3 and word & 3 == 3),
                "x87 comparison control")

        # FUCOMI sets carry for both unordered and less-than comparisons.
        for integer in (False, True):
            for fraction in (False, True):
                sign = word >> 15
                exp = word & 0x7fff
                zero = exp == 0 and not integer and not fraction
                infinity = exp == 0x7fff and integer and not fraction
                unordered = (exp != 0 and not integer) or (exp == 0x7fff and fraction)
                carry = unordered or (sign and not zero)
                valid = exp < 0x7fff and (integer or exp == 0)
                require((not carry) == (zero or (not sign and (valid or infinity))), "x87 CF")

            accepted = word < 0x7fff and (word == 0 or integer)
            exponent = word & 0x7fff
            require(accepted == (word < 0x8000 and exponent != 0x7fff and (integer or not exponent)),
                    "x87 encoding")

    for f, emin, offset in ((23, -126, 63), (52, -1022, 511)):
        single = f == 23
        lane, width, suffix = ("s", 32, "f") if single else ("d", 64, "")
        root_args = "z" if single else "z,z"
        add = str(offset) + ("" if single else "LL")
        source.require("below_min_normal", [
            f"_mm_ucomigt_s{lane}(_mm_set_s{lane}(0x1p{emin}{suffix}),_mm_load_s{lane}(&num))!=0",
        ])
        source.require("sqrt_subnormal", [
            f"const auto one=_mm_set_s{lane}(1.0{suffix});"
            f"const auto z=_mm_sub_s{lane}(_mm_or_p{lane}(_mm_load_s{lane}(&num),one),one);"
            f"const auto root=_mm_castp{lane}_si128(_mm_sqrt_s{lane}({root_args}));"
            f"return _mm_cvts{lane}_f{width}(_mm_castsi128_p{lane}(_mm_sub_epi{width}"
            f"(root,_mm_set1_epi{width if single else '64x'}({add} << {f}))));",
        ])

        # Adding the exponent bias on NEON gives the same bits as OR since the fraction cannot carry.
        neon.require("sqrt_subnormal", [
            f"return add_bits<{f}>(sqrt(add_bits<{f}>(num,{1-emin})-T(1)),-{offset});",
        ])
        neon.require("add_bits", [
            f"const auto offset=vdup_n_u{width}(static_cast<cpp::uint{width}_t>(increment)<<Shift);"
            f"const auto sum=vadd_u{width}(vreinterpret_u{width}_f{width}(vdup_n_f{width}(x)),offset);"
            f"return vget_lane_f{width}(vreinterpret_f{width}_u{width}(sum),0);",
        ])

        # Subtracting one from 1 + m*2^-f is exact and leaves a normal result even with DAZ enabled.
        unit, bias = 1 << f, 1 - emin

        # The high word increases within each binade and the unsigned subtraction wraps at its boundary.
        bits = 32 if single else 64
        down = bits - 32
        low, high = unit >> down, (255 if single else 2047) << (f-down)

        for exponent in range(1 << (bits-f)):
            for tail in (0, unit-1):
                w = (exponent*unit + tail) >> down
                reject = ((w-low) % (1 << 32)) >= high-low
                require(reject == (exponent == 0 or exponent > bias*2), "root guard")
                require((w < low) == (exponent == 0), "small root path")

        one = bias * unit
        require(one & (unit - 1) == 0 and -f >= emin, "normal rebiasing")

        for m in (1, unit - 1):
            z = Q(one | m, unit) - bias
            require(0 < z < 1 and z * Q(2)**(-2*offset) == m * Q(2)**(emin-f),
                    "exact root scaling")

        # Scaling by a power of two preserves adjacent values, midpoint ties, and parity.
        for e in range((-f)//2, 1):
            require(emin <= e - offset <= e <= 0, "root remains normal")

            for tail in (0, 1, unit - 1, unit):
                word = (bias + e) * unit + tail
                shifted = word - (offset << f)
                require(shifted >= unit and (word & (unit-1)) == (shifted & (unit-1))
                        and (shifted >> f) == (word >> f) - offset,
                        "root significand and exponent")


def root_classification():
    """Check both x86 widths of the packed-domain predicate."""

    for f, width in ((23,32),(52,64)):
        sign, modulus, unit = 1 << (width-1), 1 << width, 1 << f
        infinity = sign-unit

        # Negating the full lane before the signed comparison accounts for a borrow on SSE2.
        require((modulus-(sign-1), modulus-unit) == (sign+1, sign+infinity),
                "negative domain interval")
        require((unit | sign) % (1 << (width-32)) == 0, "high word threshold")

        for w in (0, 1, infinity-1, infinity, infinity+1, sign-1,
                  sign, sign+1, sign+unit-1, sign+infinity-1,
                  sign+infinity, sign+infinity+1, modulus-1):
            z = (-w) % modulus

            for shift in (0,width-32):
                q = (z if z < sign else z-modulus) >> shift
                bound = (unit-1) >> shift
                require((q > bound) == (sign < w <= sign+infinity), "negative root classification")


def bind_root_spans(header, source, neon):
    source.require("square_roots", [
        "if((_mm_getcsr()&_MM_MASK_MASK)!=_MM_MASK_MASK)"
        "return exceptional_roots(x,out,count);",
    ])
    source.require("roots_sse2", [
        "const auto hi=_mm_cmpgt_epi32(_mm_sub_epi64(zero,v),_mm_set1_epi32(0x000fffff));"
        "domain=_mm_shuffle_epi32(hi,_MM_SHUFFLE(3,3,1,1));",
    ])
    source.require("roots_avx2", [
        "domain=_mm256_cmpgt_epi64(_mm256_sub_epi64(zero,v),_mm256_set1_epi64x(0x000fffffffffffffLL));",
    ])
    Circuit(header, *NEON, "CCMATH_COMPILER_MSVC", "_M_ARM64").require("root_traps_enabled", [
        "return (_ReadStatusReg(ARM64_FPCR)&0x9f00)!=0;",
    ])
    Circuit(header, *NEON, "CCM_BUILTIN___builtin_arm_rsr64").require("root_traps_enabled", [
        'return (__builtin_arm_rsr64("fpcr") & 0x9f00)!=0;',
    ])
    Circuit(header, *NEON, "CCM_BUILTIN___builtin_aarch64_get_fpcr").require("root_traps_enabled", [
        "return (__builtin_aarch64_get_fpcr() & 0x9f00)!=0;",
    ])
    neon.require("root_traps_enabled", [
        '__asm__ __volatile__("mrs %0, fpcr" : "=r"(control));',
        "return (control & 0x9f00)!=0;",
    ])
    neon.require("square_roots", [
        "if(root_traps_enabled())return exceptional_roots(x,out,count);",
    ])
    neon.require("roots_128", [
        "const auto offset=vsubq_u32(vreinterpretq_u32_f32(v),vdupq_n_u32(0x00800000u));"
        "if (vmaxvq_u32(offset)>=0x7f000000u) return exceptional_roots(x,out,4);"
        "vst1q_f32(out,vsqrtq_f32(v));",
    ])
    neon.require("roots_128", [
        "const auto hi=vshrn_n_u64(vreinterpretq_u64_f64(v),32);"
        "const auto offset=vsub_u32(hi,vdup_n_u32(0x00100000u));"
        "if (vmaxv_u32(offset)>=0x7fe00000u)return exceptional_roots(x,out,2);"
        "vst1q_f64(out,vsqrtq_f64(v));",
    ])

    # Subtracting the first normal moves zero and subnormals past the upper bound.
    for frac, limit in ((23, 0x7f000000), (20, 0x7fe00000)):
        first = 1 << frac

        for i in range(1 << (32-frac)):
            for end in (0, first-1):
                w = (i << frac) | end
                require(((w-first) % (1 << 32) < limit) == (first <= w < (1 << 31)-first),
                        "NEON positive normal range")

    for simd, size in (("_mm_", 128), ("_mm256_", 256)):
        suffix = f"si{size}"
        backend = "roots_sse2" if size == 128 else "roots_avx2"
        source.require(backend, [
            f"domain={simd}cmpgt_epi32({simd}sub_epi32(zero,v),{simd}set1_epi32(0x007fffff));",
            f"any={simd}or_{suffix}(any,domain);"
            f"auto safe={simd}andnot_{suffix}(domain,v);",
            "if constexpr (!report_root_invalid)",
            f"const auto result={simd}or_{suffix}(root,{simd}and_{suffix}(domain,fallback));",
            f"if(sizeof(T)==4?{simd}movemask_ps({simd}cast{suffix}_ps(any)):"
            f"{simd}movemask_pd({simd}cast{suffix}_pd(any))) support::fenv::report_error(EDOM,CCM_FE_INVALID);",
        ])

        if size == 128:
            source.require("roots_sse2", [
                "const auto low=_mm_cmpeq_epi32(_mm_srli_epi32(v,20),zero);"
                "const auto nonzero=_mm_srai_epi32(_mm_sub_epi64(zero,v),31);"
                "const auto tiny=_mm_shuffle_epi32(_mm_and_si128(low,nonzero),"
                "_MM_SHUFFLE(3,3,1,1));",
            ])

            # With the sign and exponent clear, only +0 stays nonnegative after modular negation.
            require((1 << 52) >> 32 == 1 << 20 and (1 << 52) < 1 << 63,
                    "SSE2 tiny high word")

        for bits, fraction, set_lane, fp, delta, one in (
                (32, 23, "32", "ps", "63", "1.0f"),
                (64, 52, "64x", "pd", "511LL", "1.0")):
            def literal(number):
                return f"0x{number:0{bits//4}x}" + ("LL" if bits == 64 else "")

            if bits == 32 or size == 256:
                source.require(backend, [
                    f"const auto tiny={simd}and_{suffix}({simd}cmpgt_epi{bits}(v,zero),"
                    f"{simd}cmpgt_epi{bits}({simd}set1_epi{set_lane}({literal(1<<fraction)}),v));",
                ])

            # Even rejected lanes subtract values in [1, 2) so the subtraction is exact.
            source.require(backend, [
                f"const auto one={simd}set1_{fp}({one});"
                f"const auto mantissa={simd}and_{suffix}(v,"
                f"tiny);"
                f"const auto z={simd}sub_{fp}({simd}or_{fp}({simd}cast{suffix}_{fp}(mantissa),one),one);"
                f"const auto arg={simd}or_{suffix}({simd}and_{suffix}(tiny,{simd}cast{fp}_{suffix}(z)),"
                f"{simd}andnot_{suffix}(tiny,safe));"
                f"const auto r={simd}cast{fp}_{suffix}({simd}sqrt_{fp}({simd}cast{suffix}_{fp}(arg)));"
                f"root={simd}sub_epi{bits}(r,{simd}and_{suffix}(tiny,"
                f"{simd}set1_epi{set_lane}({delta}<<{fraction})));",
            ])

        for bits, fraction, set_lane in ((32,23,"32"),(64,52,"64x")):
            sign = 1 << (bits-1)
            unit, inf = 1 << fraction, sign-(1 << fraction)
            shift = bits - fraction

            def constant(q):
                literal = f"0x{q:0{bits//4}x}" + ("LL" if bits == 64 else "")

                return f"{simd}set1_epi{set_lane}({literal})"

            source.require(backend, [
                f"const auto abs={simd}and_{suffix}(v,{constant(sign-1)});"
                f"const auto diff={simd}sub_epi{bits}({constant(inf)},abs);"
                f"safe={simd}or_{suffix}(safe,{simd}and_{suffix}("
                f"{simd}srli_epi{bits}(diff,{shift}),{constant(unit//2)}));",
            ])

            # The sign of inf - m selects NaNs without changing the payload.
            require(-sign <= inf-(sign-1) and inf < sign and
                    sign >> shift == unit//2, "root quieting threshold")


def check_root_spans():
    root = sources.header("packed.hpp", "__sqrt")
    source = Circuit(root, *X86)
    neon = Circuit(root, *NEON, "__GNUC__=13")
    root_classification()
    bind_root_spans(root, source, neon)

    for before, after in (
        ("0x7fe00000u", "0x7fe00001u"),
        ("0x9f00", "0x8f00"),
        ("0x00800000u", "0x007fffffu"),
    ):
        neon.reject(before, after)

    for before, after in (
        ("0x000fffff", "0x000ffffe"),
        ("0x007fffff", "0x00800000"),
        ("_mm256_sub_epi64(zero, v)", "_mm256_sub_epi32(zero, v)"),
        ("_mm_sub_epi64(zero, v)", "_mm_sub_epi32(zero, v)"),
        ("_mm_srli_epi64(diff, 12)", "_mm_srli_epi64(diff, 11)"),
        ("(_mm_getcsr() & _MM_MASK_MASK) != _MM_MASK_MASK", "(_mm_getcsr() & _MM_MASK_MASK) == _MM_MASK_MASK"),
        ("0x0010000000000000LL", "0x0010000000000001LL"),
        ("_mm_andnot_si128(tiny, safe)", "_mm_and_si128(tiny, safe)"),
        ("_mm256_set1_epi32(63 << 23)", "_mm256_set1_epi32(62 << 23)"),
    ):
        source.reject(before, after)


def exponent_windows():
    # OR combines these range checks because the upper bound is a power of two.
    for fraction, bias, radii in ((23, 127, (32,)), (52, 1023, (128, 512)),
                                 (64, 16383, (128,)), (112, 16383, (128,))):
        sign = (2*bias+2) << fraction

        for radius in radii:
            base = (bias-radius) << fraction
            width = (2*radius) << fraction
            require(width & (width-1) == 0, "power of two exponent window")

            for k in range(2*bias+2):
                for bit in (0,sign):
                    low = ((k << fraction) + bit - base) % sign
                    high = low+(1 << fraction)-1
                    require(high < sign and (low < width) == (high < width)
                            and (low < width) == (-radius <= k-bias < radius),
                            "exponent window")

    for p, bias, radius in ((24,127,32), (53,1023,128)):
        require(2*(-radius-p+1) >= 1-bias and 2*radius+1 < bias, "native FMA")

    # The binary32 product is exact in binary64 but narrowing a midpoint can round twice.
    require(48 <= 53 and 2*(-126-23) >= -1022 and 2*128+1 < 1023,
            "wide binary32 FMA")
    require(53-24 == 29, "binary32 midpoint")
    print("Checked the exponent windows and the wide binary32 product")


def fma_grids():
    """Check all shifts and ranges used by the RuntimeFma.lean lemmas."""

    # Rounding the sticky term to odd requires an even addend in the same units.
    m, M = 1 << 52, (1 << 53)-1
    limit = 1 << 63

    for gap in range(-1022-2*1023,1023+2*1022+1):
        if gap > 20:
            # At cut >= 42 even the largest product contributes only a sticky bit.
            cut = gap-21
            shift = 64+cut
            require(52+gap-shift == 9 and shift-104 == gap-61, "large addend")
            require((M*M < (1 << shift)) == (cut >= 42), "all sticky")
            pmax = (M*M >> shift) | 1
            lower = (m << 9)-pmax
            upper = (M << 9)+pmax
        elif gap < -7:
            # Subtracting a discarded nonzero tail borrows one unit.
            power = gap+52

            if power >= 0:
                require(0 <= power < 64 and 0 <= 63-power < 64, "addend left")
            elif gap >= -104:
                require(0 < -power <= 52, "addend right")
            else:
                require(M < (1 << -power), "addend below one unit")

            zmax = M << power if power >= 0 else (M >> -power)+1
            require(0 < m*m-zmax <= M*M+zmax < 2**108, "two-word addition")
            lower = (m*m-zmax) >> 44
            upper = ((M*M+zmax) >> 44) | 1
        else:
            offset = max(0,gap-1)
            shift = 44+offset
            left = 52+gap-shift
            require(44 <= shift < 64 and 1 <= left <= 9, "even addend")
            require(shift-104 == offset-60, "common scale")
            upper = ((M*M >> shift) | 1)+(M << left)

            # The unsigned cutoff also rejects +2^54.
            lower = 1 << 54

            if gap <= 10:
                # Prescaling makes the high product word equal to the shifted quotient.
                require(0 <= 9-offset <= 11 and 64-11-(9-offset) == shift,
                        "prescaled factors")
                require(-960 <= -512-gap and 511-gap <= 1020, "short exponents")

        require((1 << 54) <= lower <= upper < limit, "signed conversion")

    # Rescaling must stay normal even if conversion rounds up to 2^63.
    require(-960-61 >= -1022 and 1020-60+63 <= 1023, "exact rescaling")

    # Above 2^54 every midpoint is even so an odd value preserves the side of the tie.
    for exponent in range(54,64):
        require(2**(exponent-53) % 2 == 0, "even midpoints")

    print("Checked all 6136 binary64 FMA exponent gaps and both signs")


def check_runtime_fma():
    helper = Circuit(sources.header("range_result.hpp"))
    source = Circuit(sources.header("fma.hpp", "fp"), *X86)
    helper.require("regular_exponents", [
        "constexpr U first_exponent=U(Bits::exponent_bias - Radius); constexpr U low = first_exponent << Bits::significand_length;",
        "constexpr U width = U(2*Radius) << Bits::significand_length;",
        "const U offsets = ((Bits(first).uintval() - low) | ... | (Bits(rest).uintval() - low));",
        "return (offsets & ~Bits::sign_mask) < width;",
    ])

    source.require("dispatch_fma", [
        "regular_exponents<radius>(x,y,z)",
    ])
    source.require("round_scaled", [
        "const double factor=Bits(static_cast<U>(scale+Bits::exponent_bias)<<52).get_val();",
        "volatile S operand=support::bit_cast<S>(sum);",
        "return rounding_barrier(static_cast<double>(operand))*factor;",
    ])
    source.require("try_normal_fma", [
        "!regular_exponents<512>(x,y,z)||static_cast<unsigned>(gap+7)>17U",
        "const int offset=gap>1?gap-1:0;",
        "const U ax=(a.uintval()<<11)|(U{1}<<63);",
        "const U by=(b.get_mantissa()|one)<<(9-offset);",
        "const auto product=types::multiword::mul2<U>(ax,by);",
        "const U p=product[1]|static_cast<U>(product[0]!=0);",
        "const U r=(c.get_mantissa()|one)<<(8+gap-offset);",
        "const U sum=((p^flip)-flip)+((r^minus)-minus);",
        "if(CCM_UNLIKELY(sum+(U{1}<<54)<(U{1}<<55)))return false;",
        "const int scale=exp+offset-60;",
    ])
    source.require("try_normal_fmaf", [
        "regular_exponents<32>(x,y,z)",
        "constexpr cpp::uint64_t halfway=cpp::uint64_t{1}<<28;",
        "(FPBits<double>(sum).uintval()&(2*halfway-1))==halfway",
    ])
    source.require("try_scaled_fma", [
        "output=round_scaled(sum,scale);",
        "const int exp=a.get_exponent()+b.get_exponent();",
        "const int gap=c.get_exponent()-exp;",
        "const int large=gap>0?c.get_exponent():exp;",
        "if(static_cast<unsigned>(large+960)>1980U) return false;",
        "const auto product=types::multiword::mul2<U>(a.get_mantissa()|one,b.get_mantissa()|one);",
        "const U addend=c.get_mantissa()|one;",
        "if (gap > 20)",
        "const int cut = gap - 21; U p = 1; if (cut < 42)",
        "const U high=product[1]>>cut;",
        "p=high|static_cast<U>(product[0]!=0 || (high<<cut)!=product[1]);",
        "const U r=addend<<9;",
        "sum=((p^flip)-flip)+((r^minus)-minus);scale=c.get_exponent()-61;",
        "if (gap < -7)",
        "if(gap>=-52){const int left=gap+52;lo=addend<<left;hi=(addend>>1)>>(63-left);}",
        "else if(gap>=-104){const int right=-gap-52;lo=addend>>right;"
        "sticky=(lo<<right)!=addend;}else sticky=true;",
        "const U invert=flip^minus;",
        "const U low=support::add_with_carry<U>(product[0],lo^invert,invert&static_cast<U>(!sticky),carry);",
        "const U high=product[1]+(hi^invert)+carry;",
        "const U magnitude=(high<<20)|(low>>44)|static_cast<U>(sticky||((low<<20)!=0));",
        "sum=(magnitude^flip)-flip;scale=exp-60;",
        "const int shift=gap>1?43+gap:44;const int shift_z=52+gap-shift;",
        "const U reduced=(product[1]<<(64-shift))|(product[0]>>shift);",
        "const U p=reduced|static_cast<U>((product[0]<<(64-shift))!=0);",
        "const U r=addend<<shift_z;",
        "sum=((p^flip)-flip)+((r^minus)-minus);scale=exp+shift-104;",
        "if(sum+(U{1}<<54)<(U{1}<<55))return false;",
        "const U flip=U{0}-((a.uintval()^b.uintval())>>63);",
        "const U minus=U{0}-(c.uintval()>>63);",
    ])
    source.require("try_wide_fmaf", [
        "const double product=static_cast<double>(x)*y;",
        "const double sum=rounding_barrier(product)+static_cast<double>(z);",
        "if(word-lo-1>=hi-lo-1 || (word&(2*half-1))==half) return false;",
        "output=rounding_barrier(static_cast<float>(sum));",
    ])

    for before, after in (
        ("gap + 7", "gap + 6"),
        ("addend << shift_z", "addend << shift"),
        ("low >> 44", "low >> 43"),
        ("1980U", "1981U"),
        ("(lo << right) != addend", "(lo << right) == addend"),
        ("cut < 42", "cut < 43"),
        ("2 * halfway - 1", "2 * halfway"),
        ("invert & static_cast<U>(!sticky)", "invert"),
        ("exp + offset - 60", "exp + offset - 59"),
        ("9 - offset", "8 - offset"),
        ("U{1} << 54", "U{1} << 53"),
    ):
        source.reject(before, after)

    exponent_windows()
    fma_grids()


def check_hypot():
    """Connect the integer units and input ranges to Hypot.lean and hypot.g."""
    source = Circuit(sources.header("kernel.hpp", "__hypot"))
    source.require("add", [
        "sum += square >> shift; tail = square << (Width - shift);",
        "tail = square >> (shift - Width);",
        "sticky = sticky || (tail << (shift - Width)) != square;",
        "fraction += tail; if (fraction < tail) ++sum;",
    ])
    source.require("hypot3", [
        "if (high - e > Bits::fraction_length + 1)",
        "ldexp_impl(v.get_val(), -high)",
        "const T sum = x*x + y*y + z*z;",
        "ex >= lower && ey >= lower && ez >= lower && high < upper",
    ])
    source.require("hypot_gen", [
        "constexpr int gap=(Bits::fraction_length+4)/2;",
        "hi.get_explicit_exponent()-lo.get_explicit_exponent()>=gap",
        "const auto offset=(hi.uintval() & Bits::exponent_mask)-unit_exponent;",
        "const T sx=Bits(hi.uintval()-offset).get_val();",
        "const T sy=Bits(lo.uintval()-offset).get_val();",
        "const T sum=sx*sx+sy*sy;",
        "return Bits(Bits(r).uintval()+offset).get_val();",
    ])
    source.require("hypot_range", [
        "constexpr unsigned width = precision<=24 ? 64 : precision<=53 ? 128 : 256;",
        "2*(exponent-v.get_explicit_exponent())",
        "acc.add((m*m)<<2,shift);",
        "if (acc.sum >= (Wide(1) << (2*precision+2)))",
        "sticky = sticky || (acc.sum & 3) != 0; acc.sum >>= 2; ++exponent;",
        "const bool halfway=(twice&1)!=0;",
        "const bool tail=sticky||acc.sum!=0;",
        "mode==CCM_FE_TONEAREST && halfway && (tail || (units&1)!=0)",
        "before || units<one || !halfway || (mode==CCM_FE_TONEAREST && acc.sum<=Wide(twice))",
    ])
    source.require("length", [
        "constexpr unsigned radius=digits==24?32U:128U;",
        "support::fp::regular_exponents<radius>(x,y,z...)",
        "const T sum=((x*x+y*y) + ... + (z*z));",
    ])
    source.require("root", [
        "const int n = support::bit_width(sum);",
        "if constexpr (Width>64)",
        "if(n>64)",
        "const int k=n/4;",
        "const Half top=static_cast<Half>(sum>>(2*k));",
        "const Half upper=Half(1)<<((n-2*k+1)/2);",
        "const Half a=gen::internal::impl::integer_sqrt(top,upper);",
        "const Wide base=Wide(a)<<k;",
        "const Half tail=static_cast<Half>((sum-base*base)>>(k+1));",
        "Wide r=base+Wide(tail/a); Wide square=r*r;",
        "if(square>sum){square-=(r<<1)-Wide(1); --r;}",
        "sum-=square;return r;",
        "const auto upper=cpp::uint64_t{1}<<((n+1)/2);",
        "gen::internal::impl::integer_sqrt(static_cast<cpp::uint64_t>(sum),upper);",
        "sum-=Wide(r*r);return Wide(r);",
    ])

    # Each discarded tail contributes less than a quarter unit so two such tails cannot carry.
    for p, bias, width in ((24, 127, 64), (53, 1023, 128),
                           (64, 16383, 256), (113, 16383, 256)):
        term = 4*(2**p-1)**2
        require(term < 2**(width-2) and 3*term < 2**width, "square accumulator")
        require(3*term//4 < 2**(2*p+2), "one normalization step suffices")

        # The trial quotient can reach 2^k so its square also has to fit.
        for n in range(1, 2*p+3):
            if n <= 64:
                require((n+1)//2 <= 32, "small integer root seed")
                continue

            k, half = n//4, width//2
            base, top = 2**k, 2**(n-2*k)
            upper = 2**((n-2*k+1)//2)
            require(top <= 2**half and upper**2 >= top, "block seed")
            require(2**(n-1) >= (base*base//2)**2, "block lower bound")
            require((upper*base)**2 < 2**width, "trial square overflow")

            # Dividing N - (aB)^2 by 2B leaves less than (2a + 1)B/2.
            require((2*upper+1)*base < 2**(half+1), "division width")

        for gap in range(width+2):
            shift = 2*gap

            if shift <= width:
                require((1 << width) % (1 << shift) == 0, "inexact fractional word")
            else:
                require(4*term < 2**shift, "large sticky term")

        # For x >= y > 0 the smaller coordinate changes the length by less than y^2/(2x).
        gap = (p+3)//2
        require(Q(2, 2**(2*gap)) <= Q(1, 2**(p+1)), "negligible coordinate")
        require(1-gap >= 1-bias and -2*p >= 1-bias, "scaled square underflow")
        lower, upper = (1-bias)//2, (bias-1)//2
        require(2*lower >= 1-bias and 2*upper+2 <= bias+1, "direct squared length")

        if p <= 64:
            radius = 32 if p == 24 else 128
            require(2*radius + 2 <= bias+1 and -2*radius >= 1-bias,
                    "unchecked hardware root argument")

    print("hypot: checked half-ulp accumulator, scaling, exponent gaps and rounding")


def check_sqrt():
    check_root_spans()
    source = Circuit(sources.header("sse2.hpp", "scalar"), *X86)
    header = sources.header("policy.hpp", "__sqrt")
    policy = Circuit(header, *X86)
    win32 = Circuit(header, *WIN32)
    win64 = Circuit(header, *WIN64)
    neon = Circuit(sources.header("neon.hpp", "scalar"), *NEON)
    subnormal_root(source, policy, neon, win32, win64)

    neon.reject("add_bits<23>(num, 127)", "add_bits<23>(num, 126)")
    neon.reject("add_bits<52>(num, 1023)", "add_bits<52>(num, 1024)")

    for before, after in (
        ("0x302U", "0x202U"),
        ("0x303U", "0x302U"),
        ('"=@ccae"', '"=@cca"'),
        ('"fucomi {%2, %1|%1, %2}"', '"fcomi {%2, %1|%1, %2}"'),
        ("word >= 0x7fffU", "word > 0x7fffU"),
        ("!bits.get_implicit_bit()", "bits.get_implicit_bit()"),
        ("w - low < high - low", "w - low <= high - low"),
        ("w < low && bits.uintval() != 0", "w < low"),
        ("bits == Bits::inf()", "bits.is_inf()"),
        ("sizeof(T) == 4 ? 255U : 2047U", "sizeof(T) == 4 ? 255U : 2048U"),
    ):
        policy.reject(before, after)

    for before, after in (
        ("511LL << 52", "510LL << 52"),
        ("63 << 23", "64 << 23"),
        ("_mm_or_pd(_mm_load_sd(&num), one)", "_mm_load_sd(&num)"),
    ):
        source.reject(before, after)

    win32.reject("w - low >= high - low", "w - low > high - low")
    win64.reject("bits.uintval() == 0", "false")
    win64.reject("bits.uintval() == Bits::sign_mask", "bits.is_zero()")


def check_polynomial_circuit(circuit):
    circuit.require("polynomials", [
        "return packed_polynomials<Pack>(z,coeff);",
        "const auto eval=[z,&coeff](unsigned lane) {const double low=support::multiply_add(z,"
        "coeff[1][lane],coeff[0][lane]);const double high=support::multiply_add(z,coeff[3][lane],"
        "coeff[2][lane]);return support::multiply_add(z*z,high,low); }; return {eval(0),eval(1)};",
    ])
    circuit.require("packed_polynomials", [
        "const auto low=multiply_add(v,Pack::load(coeff[1]),Pack::load(coeff[0]));"
        "const auto high=multiply_add(v,Pack::load(coeff[3]),Pack::load(coeff[2]));double pair[2]{};"
        " multiply_add(v*v,high,low).store(pair); return {pair[0],pair[1]};",
    ])


def payne_hanek_words(root):
    table = initializer(root, "EIGHT_OVER_PI", array=True, element="cpp::uint64_t")

    return [int(x.removesuffix("ULL"), 0) for x in numbers(table)]


def main():
    check_sqrt()
    check_hypot()
    check_runtime_fma()
    check_remainder()
    header = sources.header("sincos_payne_hanek.hpp")
    src = Circuit(header)
    wide = Circuit(header, *EXTENDED)
    src.require("center_fraction", [
        "fraction_bits = support::value_bits<Fixed> - (Divisor == 32 ? 6 : 4)",
        "half_units = static_cast<unsigned>(fraction >> (fraction_bits - 1));",
        "multiple = (half_units + 1U) / 2;",
    ])
    src.require("payne_hanek_reduce", [
        "bits.get_exponent() + (Divisor == 2 ? 70 : 72)",
        "const cpp::size_t index = offset / 64;",
        "const unsigned shift = offset % 64;",
    ])
    wide.require("payne_hanek_reduce", [
        "mantissa * EIGHT_OVER_PI[index + 2] + ((mantissa * EIGHT_OVER_PI[index + 3]) >> 64)",
        "mantissa * ((leading << 64) | EIGHT_OVER_PI[index + 1]) + (lower >> 64)",
        "(upper << shift) | (static_cast<Wide>(static_cast<cpp::uint64_t>(lower)) >> (64 - shift))",
    ])
    src.require("payne_hanek_reduce", [
        "((upper + carry) << shift) | (Wide{lower[1]} >> (64 - shift))",
    ])
    src.require("half_pi_product", [
        "bits.get_exponent() + 123 - digits",
        "types::UInt<Width + 192> window{};",
        "window[words - 1 - i] = EIGHT_OVER_PI[index + i];",
        "window >> (192 - shift)",
        "window.ful_mul(mantissa) >> (192 - shift)",
    ])
    trig = Circuit(sources.header("sincos_double_impl.hpp"))
    check_polynomial_circuit(trig)
    trig.require("sincos_eval", [
        "mag < Bits(T{0x1p18}).uintval()",
        "sincos_range_reduction_small<32>",
        "sincos_ph::payne_hanek_reduce<32>(static_cast<double>(x),r,&lo)",
        "polynomials(z, data::POLY)",
    ])
    trig.require("sincos_range_reduction_small", [
        "scale = 8.0 / Divisor",
        "sincos_index(x * (data::EIGHT_OVER_PI / scale))",
        "residual = x + k * (data::MPI[0] * scale)",
        "u = residual + k * ((data::MPI[1] + data::MPI[2]) * scale)",
        "*tail = ((residual - u) + correction) + k * (data::MPI[2] * scale)",
        "correction = k * (data::MPI[1] * scale)",
        "FPBits::abs_value(residual) < 2.0 * FPBits::abs_value(correction)",
        "const auto index = static_cast<unsigned>(static_cast<int>(k));",
        "if (CCM_UNLIKELY(FPBits::abs_value(residual) < 2.0*FPBits::abs_value(correction))) {"
        "const double h = residual+correction;"
        "const double d = k*(data::MPI_NEAR[0]*scale);"
        "const double e = k*(data::MPI_NEAR[1]*scale);"
        "const double v = support::fp::narrow_eval(h+d);"
        "u = support::fp::narrow_eval(v+e);"
        "if (tail!=nullptr) { const double low=(h-v)+d;"
        "const double f = k*(data::MPI_NEAR[2]*scale);"
        "*tail=((v-u)+e)+(low+f); } return index; }",
        "else { u = support::fp::narrow_eval(support::multiply_add(k,"
        "(data::MPI[1]+data::MPI[2])*scale,residual)); }",
        "support::multiply_add(k, (data::MPI[1] + data::MPI[2]) * scale, residual)",
        "support::multiply_add(k, data::MPI[2] * scale, (residual - u) + correction)",
    ])
    tangent = Circuit(sources.header("kernel.hpp", "__tan"), *EXTENDED)
    tangent.require("tan_generic", [
        "bits.get_exponent() < 22",
        "sincos_range_reduction_small<2>",
    ])
    tangent.require("tan_wide", [
        "ph::half_pi_product<256>(bits)",
    ])

    words = payne_hanek_words(wide.root)
    prefix = payne_hanek_words(src.root)
    short = len(prefix)
    require(prefix == words[:short], "short 8/pi table differs from extended prefix")
    table, bits, low, high, scale = table_bounds(words)
    print("Certified", len(words), "words including padding,", bits, "fractional bits")

    for digits, end in ((24, 127), (53, 1023)):
        for divisor, start in ((32, -5), (2, -1)):
            gap, error = centering(table, bits, digits, divisor, 128, start, end, short)
            finish_binary64(src, divisor, digits, Q(low, scale), Q(high, scale), gap, error)

    for digits in (64, 113):
        centering(table, bits, digits, 2, 256, -1, 16383, len(words))

    data = sources.header("sincos_double_data.hpp")
    small_reduction(data, Q(low, scale), Q(high, scale), 32, 2**18)
    small_reduction(data, Q(low, scale), Q(high, scale), 2, 2**22)
    polynomial(data)

    try:
        table_bounds(words[:-1] + [words[-1] ^ 1])
    except ArithmeticError:
        print("Rejected changed reduction digit")
    else:
        raise ArithmeticError("accepted changed reduction digit")


if __name__ == "__main__":
    main()
