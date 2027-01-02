# Power proof checks

Install the [Python dependencies](../../.github/ci/requirements-proofs.txt) first.
Tree-sitter reads the polynomial coefficients and checks the selected operations in each kernel.
Run the following from the repository root.

```sh
cmake -DSMOKE=ON -P tests/proofs/math/power/polynomial/check.cmake
```

Omit <code>-DSMOKE=ON</code> to run Gappa and Sollya on the extracted coefficients.
To run the full suite, including the Lean proofs, use the following command instead.

```sh
cmake -P tests/proofs/math/power/check.cmake
```

The ULP bounds cover the exponential polynomial before rounded reconstruction.
They apply to a compiled kernel when its operations follow the non-FMA, round-to-nearest model in the [proof note](../../docs/proofs/power/POW_PROOF.tex).

If you change the coefficients or the order of evaluation, please update both the [proof scripts](../../tools/proofs/) and the note.
The [standalone ULP probe](math/power/pow_accuracy_probe.cpp) runs separately from CTest.

## Boundary checks

The following checks use canonical x87 values with 64 bits of precision, or IEEE binary32 and binary64 with gradual underflow.
The rounded operations use separate steps without contraction. The four modes are nearest with ties to even, upward, downward and toward zero.
These checks have finite inputs and make no claims about signed zeros, NaNs, exception flags or errno.

- [Lean](lean/CCMath/Math/BoundaryCases.lean) checks the odd-integer predicate used by [powl](../../include/ccmath/math/power/__pow/powl.hpp) for four exponent magnitudes from 2⁶³ − 1 to 2⁶³ + 1. It also proves the nearest-even quotient and signed residue at the binary64 tie, the adjacent inputs and the next tie, in units of 2⁻¹⁰⁷⁴.
- [Gappa](math/remainder_tie.g) verifies the binary floating-point identities for a positive half-divisor tie in all four modes. The [remainder kernel](../../include/ccmath/math/basic/__fmod/fmod_impl.hpp) now compares exact integer residues. The Gappa lemma does not establish correctness of the integer reduction or quotient parity.
- [Sollya](math/lgamma_float.sollya) bounds log |Γ(−0x1.9c0102p+1)| using 36 applications of the [recurrence](https://dlmf.nist.gov/5.5#E1). For the positive shifted argument the [Stirling remainder](https://dlmf.nist.gov/5.11#ii) lies between zero and the first omitted term. Both interval endpoints round to the same binary32 reference in each mode. This checks the reference in [lgamma_test.cpp](../src/math/misc/lgamma_test.cpp) independently of the runtime implementation.

## Exact remainders

[The Lean model](lean/CCMath/Math/Remainder.lean) checks the integer part
of the [shared kernel](../../include/ccmath/math/basic/__fmod/fmod_impl.hpp).
For a normalized p-bit significand and nonnegative exponent gap, express
the dividend in units of the divisor's least significant bit. The aligned
integer n can exceed the machine word. Reducing after each left shift
gives the same residue as shifting by the full gap first. When
the whole numerator fits in a word, a single remainder suffices. For a
divisor with a factor 2^k and a gap k, divide out that factor before
reduction and scale the result by 2^k. Subnormals and the first normal
binade share a fixed binary scale, so two such inputs can use their raw
magnitudes as integers.

The scalar binary32 truncating path also handles nearby normal
magnitudes by a single subtraction. The unsigned encoding difference
is less than 2^21 after establishing |x| ≥ |y|. Doubling a normal
magnitude advances the encoding by 2^23 unless the result overflows,
in which case |x| < 2|y| already. Thus the quotient is one and the
subtraction is exact by Sterbenz's lemma. The divisor's biased exponent
is at least 24. The smallest nonzero difference is therefore normal
even on machines that flush subnormals. An equality test copies the
dividend's sign onto zero before any subtraction, including in downward
rounding mode.

For x86 extended precision the runtime checks both explicit integer
bits and the exponents before executing [FPREM](https://intel.github.io/SDM/instruction/FPREM.html)
or [FPREM1](https://intel.github.io/SDM/instruction/FPREM1.html). A gap below
64 ensures a complete reduction. A divisor with biased exponent at least
65 ensures the spacing in the preceding binade is at least the smallest
normal. A still smaller dividend is its own remainder.
Only the two functions without quotient outputs use these instructions.
Some x87 emulators clear the quotient bits of the status word even for
a complete reduction. For `remquo` the integer kernel works modulo
eight times the normalized divisor. The low three quotient bits suffice
to break ties and to return the signed quotient modulo eight, including
a carry from seven to zero. The [MPFR tests](../shared/oracle/mpfr_reductions.cpp)
repeat the calculations with all three x87 precision settings.

For a 64-bit significand and a wide integer type, `liftedShift`
justifies setting aside the three final shifts for the quotient bits.
For the remaining exponent gap up to 512, process at most eight
double-word divisions. For a longer gap compute the power of two modulo
the normalized divisor from the leading bits of the exponent.
The prefix is initially at most 63. At each subsequent bit square the
residue and double it for a set bit. `squareBit`, `doubleResidue` and
`applyFactor` prove these steps. Every dividend is below d × 2^64,
so a single x86-64 unsigned divide can return the residue. A power of
two modulus only needs a mask. In the portable chunk loop a zero residue
survives any remaining shift by `exhausted`.

For larger aligned inputs, the MSVC x64 path uses one
[`_udiv128` instruction intrinsic](https://learn.microsoft.com/en-us/cpp/intrinsics/udiv128)
through gap 63. For binary32 on Win32,
[`_udiv64`](https://learn.microsoft.com/en-us/cpp/intrinsics/udiv64)
extends the one-word case through gap 31. If X and d have the same
significand width, X < 2d, so the high word of X × 2^gap is at most
floor(X/2), strictly below d. Both shifts are positive and strictly
smaller than the word size. The quotient fits even after a possible
increment. Larger gaps use the modular reduction below.

For portable binary64 at gaps 12 through 31, set B = 2^20, n = X × 2^gap
and a = floor(d/B). We have n/d < 2^32 ≤ a. Shifting X left 11 places,
then right by 31−gap, gives floor(n/B) without overflowing the first
shift. The Lean theorem `highQuotient` proves that dividing that value by a
gives floor(n/d) or exactly one more. In the latter case the signed
difference lies in [−d, 0). In the former it lies in [0, d). Since d is
below 2^53, bit 63 of the wrapped unsigned difference distinguishes the
two cases. `correctHigh` checks the recovery of the quotient and residue.
The [source checks](../../tools/proofs/math/check_reduction.py) verify
these width preconditions and reject changes to the shift guard,
truncation and correction.

The Win32 binary64 path estimates small quotients from the leading 17 bits.
Through gap 14 its overestimate is below 3/4 in absolute value. The guard
excludes the last binade because rounding the quotient upward can yield
2^(gap+1), making the high product overflow in that binade.
The upper estimate can exceed the exact integer quotient by one. Splitting
the divisor into 27 and 26 bits makes each product exact. The same split
supports the non-FMA packed binary64 path through a quotient of 2^25.
The packed binary32 path splits both operands into 12-bit pieces.
For the upper and lower quotient digits use Y = 4096y and Y = y
respectively. For the chosen digit d, the current input A satisfies
(d−1/2)Y ≤ A < (d+1)Y, except that a negative residual from the first
step requires a zero second digit. A zero digit leaves A unchanged.
If A < Y and d is nonzero, d = 1 and A ≥ Y/2. Both A−high(Y) and A−Y
are then exact by Sterbenz's lemma. Otherwise A is on the grid of Y.
In units of ulp(Y), A−dY fits in 24 bits. The first difference
(A−dY)+d×low(Y) is below 2^25. If it reaches 2^24 then A is already
an even multiple of the unit, as is d×high(Y). Both products have at
most 24 significant bits. The bound check covers the carry into the
upper digit when the nearest quotient is 2^23.

The [packed paths](../../include/ccmath/math/basic/__fmod/packed.hpp)
test integer encodings before arithmetic. A prefix can copy x directly
if |x| < |y| for truncation or |x| ≤ |y|/2 for nearest-even. With a
normal half-divisor, halving subtracts one exponent step from the
encoding. The nearest test includes the even tie at zero. The prefix
check rejects nonfinite divisors and excludes nonfinite dividends by
construction. SSE2 can process isolated misses in this prefix with the
scalar kernel. It reloads the sticky exception flags before switching
to directed division. Unmasked traps select ordered scalar evaluation.

For positive magnitudes the quotient is rounded toward zero. Every
integer and half-integer through the ratio limit is representable.
The rounded value has the correct floor. SSE2 tests the exact residual
against y/2, incrementing on equality only for an odd quotient. AVX2
rounds that value to the nearest even integer for the nearest variants.
It can undershoot the desired quotient by one if division rounded down
to a half-integer. The theorem `directedDivision` shows that only
a strict residual greater than y/2 needs correction. An exact tie keeps
its parity. Exact cancellation produces +0 under truncation, so applying
the dividend sign restores the required zero sign. In mixed AVX2 groups
the kernel substitutes (0,1) in rejected lanes, keeps unresolved inputs
intact for scalar reduction and reports invalid operations after
restoring MXCSR. The [array oracle](../shared/oracle/mpfr_packed_remainders.cpp)
checks each result, quotient bits, sticky flags, aliasing, rounding and
reporting, including inputs with denormal flushing enabled.

For wider gaps in binary32 and binary64 let m be the modulus and let
B = 2^w. Use w = 32 for the Win32 binary32 path and w = 64 for the
other wide divides. Each intermediate r is congruent to the processed
prefix and lies in [0, 2m). Normalize the modulus by a power of two S
so D = mS is in [B/2, B). The high word B−1−D of the reciprocal
numerator after subtracting BD is less than D, so the hardware division
fits. For u = rS/2 the quotient estimate for a (w−1)-bit shift is
u + floor(uv/B), where B+v = floor((B²−1)/D). The divisor of a partial
step is a power of two. The Lean lemmas `reciprocal` and `partialWord`
show that the estimate cannot exceed the true integer quotient and can
fall short by at most one. In the notation of `reciprocal` the scale is
B²/S and the numerator is r shifted by at most w−1 bits. `wrappedSubtract`
justifies taking the low word even if the shifted integer overflows,
since the difference lies in [0, 2m). Only the last step needs a
conditional subtraction (`correctOnce`).

Without a native wide divide the portable path uses a reciprocal scaled
by 2^63. For moduli over 32 bits the leading 32 bits are rounded up by
one unit while the residue is rounded down. The exact-rational
[bound check](../../tools/proofs/math/check_reduction.py) accounts for
the numerator, denominator and reciprocal errors. Their sum after
scaling by 2^28 is at most 5/8. For smaller moduli there is no operand
truncation. The single remaining reciprocal error after scaling is less
than one. In both cases the product with the reciprocal fits in 64 bits
since the truncated numerator is less than twice the rounded divisor.
For extended formats the ordinary bounded shifts still fit in the wider
integer storage.

For `fmod`, the modulus is d, the divisor's integer significand. In the
nearest-even case the modulus is 8d. Dividing the resulting residue by d
recovers the quotient modulo eight. The proof checks that both rounding
tests agree, the chosen residue is at most half the divisor in magnitude,
every tied quotient is even, and adding the correction preserves the low
three quotient bits including wraparound. A smaller dividend can only
require a correction at an exponent gap of zero or one. The model proves
the smaller-dividend and exponent comparisons and verifies that an
overshoot correction cannot flip the sign of an exact zero.

Run `python3 tools/proofs/math/check_reduction.py` to check the corresponding
operations in the header, the binary32 and binary64 alignment limits,
and negative controls for quotient parity and the partial shift. At the
smallest biased divisor exponent p admitted for truncation, removing
p−1 fraction bits leaves a normal scale. For nearest-even use p+1,
because the adjacent lower binade has half that spacing. At smaller
exponents the integer difference in `adjacentDifference` preserves
cancellation across that boundary even with FTZ. An integer residue below
2^p is exactly representable. After scaling, every nonzero result lies on
the original format's grid, down to the least subnormal. The Win32 path
handles integer zero separately because its conversion helper can return
negative zero in downward rounding.

Run `cmake -P tools/proofs/check.cmake tests/proofs/lean/CCMath/Math/Remainder.lean`
to replay the model. It assumes normalized nonzero magnitudes. The model
does not verify C++ extraction of the significands, signs, reconstruction,
or exceptional inputs. [The MPFR oracle](../shared/oracle/mpfr_reductions.cpp)
exercises those finite paths in all four rounding modes. The conformance
and unit tests cover exceptional cases.

## Other polynomial approximations

The [coefficient checker](../../tools/proofs/math/check_coefficients.py) reads the constants from the headers.
It bounds the approximation error on the reduced intervals before floating-point evaluation.
The [reduction checks](../../tools/proofs/math/check_reduction.py) cover the separate steps needed to obtain those arguments.
The [binary64 sine and cosine checks](../../tools/proofs/math/trig/sincos_grid.py) also cover table selection and reconstruction.

Run these commands from the repository root. Use Sollya to regenerate the coefficients and compare them with the headers.

```sh
python3 tools/proofs/math/check_coefficients.py --sollya
python3 tools/proofs/math/check_reduction.py
python3 tools/proofs/math/misc/gamma.py --check
```

The [gamma check](../../tools/proofs/math/misc/gamma.py) compares tables generated at different precisions.
The [erfc](../../tools/proofs/math/misc/erf.py) and [asin](../../tools/proofs/math/trig/asin_table.py) checks use the
[continued fraction for erfc](https://dlmf.nist.gov/7.9#E1) and the [power series for asin](https://dlmf.nist.gov/4.24#E1), respectively.

## Runtime FMA and square roots

When [runtime detection](../../docs/CPU_TARGETS.md) is enabled, a baseline x86 build checks processor and OS support before using FMA3. A static FMA target uses the instructions directly.
[Sollya](math/fma_range.sollya) checks the exponent limits in [in_hardware_range](../../include/ccmath/__internal/support/fp/fma.hpp).
For binary32 and binary64, respectively, the allowed nonzero inputs have unbiased exponents in [−40, 40] and [−459, 459].
The largest possible absolute product plus addend is below the largest finite value.

[Lean](lean/CCMath/Math/RuntimeFma.lean) measures signed inputs in units of the smallest subnormal.
It proves that the lower bounds on the exponents make the exact product plus addend either zero or at least the smallest normal in magnitude, even after cancellation.
These bounds rule out range errors. The runtime still needs to preserve the rounding mode and the inexact flag.

The public software shortcut for binary64 retains an integer product
with an odd low bit whenever a nonzero tail has been discarded. The
same Lean file proves the odd rounding invariant, sign changes,
addition of an even term, subtraction with a borrow and preservation of
comparisons with even thresholds. The [source checks](../../tools/proofs/math/check_reduction.py)
connect these facts to the shifts, exponent guards and signed conversion
for all 6,136 possible normal input exponent gaps. Cancellation below
the threshold falls back to the full integer kernel. For binary32 the
product fits exactly in binary64. A sum on a binary32 midpoint returns
to the full kernel to avoid double rounding. [MPFR tests](../shared/oracle/mpfr_common_fma.cpp)
check the result bits, flags, and range errors for all four modes.
The proofs assume correctly rounded conversions and do not model
compiler code generation or floating-point environment changes.

[Gappa](math/sqrt_inputs.g) checks the arguments to [sqrt_unchecked](../../include/ccmath/math/power/__sqrt/policy.hpp) in all four rounding modes for binary32 and binary64.
Given the reduced magnitude in atan in [0, 1], the rounded sum of one and its square lies in [1, 2].
For the acos kernel with magnitude in [0.5, 1], the half-difference lies in [0, 0.25] with separate or fused operations.
The checks assume those input intervals and do not cover CPU dispatch, special inputs, flags or errno.

[Gappa bounds for hypot](math/hypot.g) cover direct sums of two or three
squares in the fast exponent windows, the widened binary32 fallback and
the sums normalized around the largest coordinate. The
[implementation](../../include/ccmath/math/power/__hypot/kernel.hpp)
uses an integer sum of squares near the ends of the exponent range.
Its unit of **length** is half the result spacing. A second word and a
sticky bit retain fractional information about the **square**.

[Lean](lean/CCMath/Math/Hypot.lean) checks carries, one-step normalization,
integer-root bounds, halfway cases and the comparison at the normal boundary.
For a large radicand N, the algorithm starts with the square root of the leading
block. If its contribution to the root is c, the remaining digits are at most
one below the integer quotient of (N − c²) by 2c. One square comparison suffices
to correct that estimate. The source checks verify the block sizes and
intermediate bounds for all supported precisions. These certificates cover
the indicated steps. The [MPFR tests](../shared/oracle/mpfr_hypot.cpp)
measure the final results, including the ordinary floating-point paths.

[The reduction checker](../../tools/proofs/math/check_reduction.py) binds the x86
subnormal square-root scale and high-word guard to the implementation. It checks
the admissible exponent range and unchanged significand and parity on the scaled
grid. The packed checks cover the signed comparison for negative numbers and
the integer quiet bit calculation when exception reporting is off. They include
negative controls for the two x86 widths and the Arm64 rejection thresholds.
[The MPFR array test](../shared/oracle/mpfr_packed_sqrt.cpp) separately checks
values and exception flags in the resulting binaries.

For the x87 extended format the checker enumerates all sign, exponent
and integer-bit combinations and all 65,536 possible control words.
The [Intel instruction manual](https://cdrdv2-public.intel.com/843827/253665-sdm-vol-1-dec-24.pdf#page=210)
specifies the effect of precision control on `FSQRT`. The native instruction is
trusted when both precision bits are set and the denormal exception is
masked. Other environments use CCMath's integer digit recurrence. With
invalid also masked and exception reporting enabled, x86-64 can use
[FUCOMI](https://intel.github.io/SDM/instruction/FCOMI-FCOMIP-FUCOMI-FUCOMIP.html)
to classify the operand directly on the x87 stack. The binding checks the
extra mask bit and carry condition. It tests both zero signs, infinities,
unordered inputs and both states of the fraction field. The
[extended square-root oracle](../shared/oracle/mpfr_sqrt_extended.cpp)
sets the precision control to 64, 53 and 24 significant bits and checks the
result against a full-width reference in all four rounding modes. Inputs
include powers of two, their immediate neighbors and a sampled significand
at every exponent. The test checks preservation of the control word and
rejects an inexact exception for any exact square.

Run these checks from the repository root. The Sollya script should print both `PASS FMA range 24 40` and `PASS FMA range 53 459`.

```sh
cmake -P tools/proofs/check_lean.cmake tests/proofs/lean/CCMath/Math/RuntimeFma.lean
cmake -P tools/proofs/check_lean.cmake tests/proofs/lean/CCMath/Math/Hypot.lean
python3 tools/proofs/check_gappa.py tests/proofs/math/hypot.g
python3 tools/proofs/check_gappa.py tests/proofs/math/sqrt_inputs.g
python3 tools/proofs/math/check_reduction.py
sollya --noprompt --warnonstderr tests/proofs/math/fma_range.sollya
```

## Central interval of lgamma for double

[check_lgamma.py](math/check_lgamma.py) reads the center and all 17 binary64 coefficients from [log_gamma_central](../../include/ccmath/math/misc/__lgamma/lgamma_double_impl.hpp) and checks the reduction base in [gamma_data.hpp](../../include/ccmath/__internal/math/misc/gamma_data.hpp).
The coefficients come from mpmath 1.3.0 at 90 decimal digits, using chebyfit on loggamma(167/64 + d) for d in [−15/64, 49/64] with 17 terms, then reversing the list and rounding to binary64.

For x in [2.375, 3.375], the reference is log Γ(x). [Sollya](math/lgamma_double.sollya) shifts x by 32 using the recurrence above, bounds the Stirling remainder by the next term and encloses the remaining expression with a degree 36 Taylor model.
It checks the absolute error of the stored polynomial against 2⁻⁵⁵ on four subintervals.

The evaluation model assumes IEEE binary64, gradual underflow and any of the four modes above. Subtracting the center is exact by Sterbenz's lemma.
On 256 subintervals the script propagates one spacing of error per product and sum in gamma_polynomial, which also covers fused multiply-add.
It bounds the error before the final rounding in units of the smallest binary64 spacing over the enclosed positive outputs.
The check covers only this polynomial. It excludes argument reduction outside the interval, the float recurrence, system library calls, exceptional inputs, flags and errno.

## Running the checks

Run from the repository root. Both Sollya checks require a success marker.

```sh
lean tests/proofs/lean/CCMath/Math/BoundaryCases.lean
gappa tests/proofs/math/remainder_tie.g
sollya --noprompt --warnonstderr tests/proofs/math/lgamma_float.sollya | grep -F 'PASS lgamma binary32'
python3 tests/proofs/math/check_lgamma.py
```
