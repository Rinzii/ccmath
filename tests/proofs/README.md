# Power proof checks

From the repository root, run this command to check that the binary32 and binary64 polynomial proofs match the kernel sources.

```sh
cmake -DSMOKE=ON -P tests/proofs/math/power/polynomial/check.cmake
```

Leave off `-DSMOKE=ON` to also run Gappa and Sollya.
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
- [Gappa](math/remainder_tie.g) assumes exact reduction modulo eight divisors in [remquo_gen](../../include/ccmath/math/basic/__remquo/kernel.hpp). For the positive tie it verifies that subtracting four divisors gives exactly half a divisor and that adding the residue to itself reproduces the divisor in every mode. The preceding fmod reduction is a separate obligation.
- [Sollya](math/lgamma_float.sollya) bounds log |Γ(−0x1.9c0102p+1)| using 36 applications of the [recurrence](https://dlmf.nist.gov/5.5#E1). For the positive shifted argument the [Stirling remainder](https://dlmf.nist.gov/5.11#ii) lies between zero and the first omitted term. Both interval endpoints round to the same binary32 reference in each mode. This checks the reference in [lgamma_test.cpp](../src/math/misc/lgamma_test.cpp) independently of the runtime implementation.

## Central interval of lgamma for double

[check_lgamma.py](math/check_lgamma.py) reads the center and all 17 binary64 coefficients from [log_gamma_central](../../include/ccmath/math/misc/__lgamma/lgamma_double_impl.hpp) and checks the reduction base in [gamma_data.hpp](../../include/ccmath/__internal/math/misc/gamma_data.hpp).
The coefficients come from mpmath 1.3.0 at 90 decimal digits, using chebyfit on loggamma(167/64 + d) for d in [−15/64, 49/64] with 17 terms, then reversing the list and rounding to binary64.

For x in [2.375, 3.375], the reference is log Γ(x). [Sollya](math/lgamma_double.sollya) shifts x by 32 using the recurrence above, bounds the Stirling remainder by the next term and encloses the remaining expression with a degree 36 Taylor model.
It checks the absolute error of the stored polynomial against 2⁻⁵⁵ on four subintervals.

The evaluation model assumes IEEE binary64, gradual underflow and any of the four modes above. Subtracting the center is exact by Sterbenz's lemma.
On 256 subintervals the script propagates one spacing of error per product and sum in gamma_polynomial, which also covers fused multiply-add.
It bounds the error before the final rounding in units of the smallest binary64 spacing over the enclosed positive outputs.
The check covers only this polynomial. It excludes argument reduction outside the interval, the float recurrence, system library calls, exceptional inputs, flags and errno.

## Subnormal classification

[Lean](lean/CCMath/Math/Compare/IsSubnormal.lean) models the test in [issubnormal_gen](../../include/ccmath/math/compare/__issubnormal/kernel.hpp) with the [FPBits](lean/CCMath/FP/FPBits.lean) operations: a zero exponent field and a nonzero fraction.
For every binary32 and binary64 encoding of either sign, it proves that the test holds exactly when the encoding denotes a real number x with 0 < |x| < 2^emin, the smallest positive normal value.
The corollaries show that the test is false for both zeros, every normal number, both infinities and every NaN.
The proof covers only the values of encodings. The unit tests check the compiled code, the builtin path, errno and the exception flags.

The file imports the FPBits model, so replay the whole directory. Lean, leanchecker and nanoda must be on your PATH.

```sh
cmake -P tools/proofs/check.cmake tests/proofs/lean
```

## Running the checks

Run from the repository root. Both Sollya checks require a success marker.

```sh
lean tests/proofs/lean/CCMath/Math/BoundaryCases.lean
gappa tests/proofs/math/remainder_tie.g
sollya --noprompt --warnonstderr tests/proofs/math/lgamma_float.sollya | grep -F 'PASS lgamma binary32'
python3 tests/proofs/math/check_lgamma.py
```
