# ULP status

We report the [error for each function](#accuracy-by-function) in units in the last place (ULP).
You can also check [which rounding modes we test](ROUNDING_STATUS.md).

## How to read this

| Class                   | What it means                                              |
|-------------------------|------------------------------------------------------------|
| Exact                   | We expect an exact result when the value is representable. |
| Correctly rounded       | We aim to round the exact result once in the active mode.  |
| Bounded                 | We report the error over the inputs we tested.             |
| Not a rounding function | ULP doesn't apply to the result.                           |
| Not implemented         | See the [function list](STATUS.md) for what's left to do.  |

For each input, we measure the distance between the result and its [expected value](../tests/shared/oracle/README.md#reading-the-results).
**Max ULP** is the largest distance we measured and **Avg ULP** is the average over the same inputs.
We [check zeros, infinities, and NaNs separately](../tests/shared/oracle/mpfr_unary_common.hpp).
If one of these results is wrong, we count it as a failure and leave it out of both measurements.

You can [test the public function or the generic implementation](../tests/shared/oracle/README.md#measuring-ulp-error).
The public function can use native instructions and handles special cases.

## Historical boundary cases

On macOS ARM64 with Apple Clang 21, we compared [lgamma for float](../tests/src/math/misc/lgamma_test.cpp) with MPFR 4.2.2 at 256 bits, rounded to binary32.
For each rounding mode we checked 42,113 inputs, including neighbors of negative poles, 1, 2 and −0x1.9c0102p+1.
The largest error was 0 ULP for both the public function and the generic kernel in each mode.
On a separate sample of 26 float inputs, the public function on Windows x64 with MSVC 19.27 and 19.51 reached 2 ULP in nearest and downward rounding and 1 ULP in upward and toward-zero rounding.

For double, we measured the following maximum errors in ULP against MPFR on ARM64. The central interval, recurrence and root samples use 192-bit references.

| Sample | Path | Inputs per mode | Nearest | Upward | Downward | Toward zero |
|---|---|---:|---:|---:|---:|---:|
| [2.375, 3.375] | Generic | 1,048,576 | 1 | 2 | 1 | 1 |
| [2.375, 3.375] | Public | 1,048,576 | 3 | 4 | 3 | 3 |
| (3.375, 8) | Generic | 524,288 | 2 | 4 | 3 | 3 |
| Recurrence, including inputs near −2.875 | Generic | 524,288 | 2 | 3 | 3 | 2 |
| Neighborhoods of roots | Generic | 16,384 | 1 | 4 | 4 | 3 |
| Reduction and overflow boundaries | Generic | 41,541 | 2 | 3 | 3 | 3 |
| Reduction and overflow boundaries | Public | 41,541 | 2 | 3 | 3 | 3 |

The root sample reached 4 ULP at −0x1.3a7fc9600f86cp+1 in upward and downward rounding.
The [Sollya check](../tests/proofs/README.md#central-interval-of-lgamma-for-double) covers the central polynomial only.

On the same ARM64 host, [generic hypot](../tests/src/math/power/hypot_cbrt_test.cpp) matched MPFR on 13,456 float and 16,144 double cases per mode near overflow, including the overflow and inexact flags.

On macOS ARM64 with Apple Clang 21 and GCC 16.2, the [logaddexp tests](../tests/shared/oracle/mpfr_logaddexp.cpp) checked 6,587 pairs per type in each rounding mode.
The public function and the generic kernel with the arguments reversed matched MPFR on every pair. The sample includes cancellation, rounding midpoints and underflow. On this target long double has the same precision as double.
The [standalone Sollya reference](../tests/proofs/math/logaddexp.sollya) checks the constants and approximation bounds before rounding.

These samples leave the full-domain measurements below unchanged.

## Updating the tables

From the repository root, [run the measurements](../tools/measure_ulp.sh) and then regenerate the tables.

```sh
tools/measure_ulp.sh --exhaustive-float
tools/measure_ulp.sh --functions pow
python3 tools/ulp_status.py
```

For unary functions, --exhaustive-float checks the full binary32 range. We sample the binary64 inputs.
For pow, we sample pairs of inputs for both types.
The [generator](../tools/ulp_status.py) reads the summaries in tests/rigorous/oracle_logs and the [function registry](../tools/ulp_status_registry.json).

## Accuracy by function

If a table has a **Tested kernel** column, the measurements are for that implementation in round-to-nearest mode.
A **Max ULP** of 0 means every result we scored matched the reference. We mark missing measurements as **pending**.
See the [extended precision tests](../tests/shared/oracle/mpfr_extended.cpp) for binary80 and binary128.
On platforms where long double has the same format as double, the binary64 results apply.

In the other tables, a zero is the accuracy goal for that function.
The rounding mode can still affect [fdim near overflow](../tests/src/math/basic/fdim_test.cpp) and [ldexp and scalbn near the limits of the type](../tests/src/math/fmanip/ldexp_test.cpp).

<!-- BEGIN GENERATED: tools/ulp_status.py -->

> No campaign summaries found yet. Run `tools/measure_ulp.sh` then `tools/ulp_status.py`.

### Basic

| Function  | Class                   | Max ULP | Avg ULP | Notes                                                                                                     |
|-----------|-------------------------|---------|---------|-----------------------------------------------------------------------------------------------------------|
| fabs      | Exact                   | 0       | 0       |                                                                                                           |
| fdim      | Exact                   | 0       | 0       |                                                                                                           |
| fma       | Correctly rounded       | 0       | 0       | Native FMA where trusted, exact software fallback otherwise. Validated by the MPFR fma all-mode campaign. |
| fmax      | Exact                   | 0       | 0       |                                                                                                           |
| fmin      | Exact                   | 0       | 0       |                                                                                                           |
| fmod      | Exact                   | 0       | 0       | Exact remainder by construction.                                                                          |
| remainder | Exact                   | 0       | 0       |                                                                                                           |
| remquo    | Exact                   | 0       | 0       |                                                                                                           |
| nan       | Not a rounding function | n/a     | n/a     | Constructs a NaN payload. No rounded result.                                                              |

### Comparison

| Function       | Class                   | Max ULP | Avg ULP | Notes |
|----------------|-------------------------|---------|---------|-------|
| fpclassify     | Not a rounding function | n/a     | n/a     |       |
| isfinite       | Not a rounding function | n/a     | n/a     |       |
| isgreater      | Not a rounding function | n/a     | n/a     |       |
| isgreaterequal | Not a rounding function | n/a     | n/a     |       |
| isinf          | Not a rounding function | n/a     | n/a     |       |
| isless         | Not a rounding function | n/a     | n/a     |       |
| islessequal    | Not a rounding function | n/a     | n/a     |       |
| islessgreater  | Not a rounding function | n/a     | n/a     |       |
| isnan          | Not a rounding function | n/a     | n/a     |       |
| isnormal       | Not a rounding function | n/a     | n/a     |       |
| isunordered    | Not a rounding function | n/a     | n/a     |       |
| signbit        | Not a rounding function | n/a     | n/a     |       |

### Exponential

| Variant              | Class   | Max ULP | Avg ULP | Tested kernel                               | Notes |
|----------------------|---------|---------|---------|---------------------------------------------|-------|
| expf (binary32)      | Bounded | pending | pending | ccm::_internal::gen::exp_gen<float>         |       |
| exp (binary64)       | Bounded | pending | pending | ccm::_internal::gen::exp_gen<double>        |       |
| expl (long double)   | Bounded | pending | pending | ccm::_internal::gen::exp_gen<long double>   |       |
| exp2f (binary32)     | Bounded | pending | pending | ccm::_internal::gen::exp2_gen<float>        |       |
| exp2 (binary64)      | Bounded | pending | pending | ccm::_internal::gen::exp2_gen<double>       |       |
| exp2l (long double)  | Bounded | pending | pending | ccm::_internal::gen::exp2_gen<long double>  |       |
| expm1f (binary32)    | Bounded | pending | pending | ccm::_internal::gen::expm1_gen<float>       |       |
| expm1 (binary64)     | Bounded | pending | pending | ccm::_internal::gen::expm1_gen<double>      |       |
| expm1l (long double) | Bounded | pending | pending | ccm::_internal::gen::expm1_gen<long double> |       |
| logf (binary32)      | Bounded | pending | pending | ccm::_internal::gen::log_gen<float>         |       |
| log (binary64)       | Bounded | pending | pending | ccm::_internal::gen::log_gen<double>        |       |
| logl (long double)   | Bounded | pending | pending | ccm::_internal::gen::log_gen<long double>   |       |
| log1pf (binary32)    | Bounded | pending | pending | ccm::_internal::gen::log1p_gen<float>       |       |
| log1p (binary64)     | Bounded | pending | pending | ccm::_internal::gen::log1p_gen<double>      |       |
| log1pl (long double) | Bounded | pending | pending | ccm::_internal::gen::log1p_gen<long double> |       |
| log2f (binary32)     | Bounded | pending | pending | ccm::_internal::gen::log2_gen<float>        |       |
| log2 (binary64)      | Bounded | pending | pending | ccm::_internal::gen::log2_gen<double>       |       |
| log2l (long double)  | Bounded | pending | pending | ccm::_internal::gen::log2_gen<long double>  |       |
| log10f (binary32)    | Bounded | pending | pending | ccm::_internal::gen::log10_gen<float>       |       |
| log10 (binary64)     | Bounded | pending | pending | ccm::_internal::gen::log10_gen<double>      |       |
| log10l (long double) | Bounded | pending | pending | ccm::_internal::gen::log10_gen<long double> |       |

### Float manipulation

| Function   | Class                   | Max ULP | Avg ULP | Notes                          |
|------------|-------------------------|---------|---------|--------------------------------|
| copysign   | Exact                   | 0       | 0       |                                |
| frexp      | Exact                   | 0       | 0       |                                |
| ilogb      | Not a rounding function | n/a     | n/a     | Returns an integer exponent.   |
| ldexp      | Exact                   | 0       | 0       |                                |
| logb       | Exact                   | 0       | 0       |                                |
| modf       | Exact                   | 0       | 0       |                                |
| nextafter  | Exact                   | 0       | 0       |                                |
| nexttoward | Exact                   | 0       | 0       |                                |
| nextup     | Exact                   | 0       | 0       |                                |
| nextdown   | Exact                   | 0       | 0       |                                |
| scalbn     | Exact                   | 0       | 0       | long double is slow but exact. |

### Hyperbolic

| Variant              | Class   | Max ULP | Avg ULP | Tested kernel           | Notes |
|----------------------|---------|---------|---------|-------------------------|-------|
| acoshf (binary32)    | Bounded | pending | pending | ccm::acosh<float>       |       |
| acosh (binary64)     | Bounded | pending | pending | ccm::acosh<double>      |       |
| acoshl (long double) | Bounded | pending | pending | ccm::acosh<long double> |       |
| asinhf (binary32)    | Bounded | pending | pending | ccm::asinh<float>       |       |
| asinh (binary64)     | Bounded | pending | pending | ccm::asinh<double>      |       |
| asinhl (long double) | Bounded | pending | pending | ccm::asinh<long double> |       |
| atanhf (binary32)    | Bounded | pending | pending | ccm::atanh<float>       |       |
| atanh (binary64)     | Bounded | pending | pending | ccm::atanh<double>      |       |
| atanhl (long double) | Bounded | pending | pending | ccm::atanh<long double> |       |
| coshf (binary32)     | Bounded | pending | pending | ccm::cosh<float>        |       |
| cosh (binary64)      | Bounded | pending | pending | ccm::cosh<double>       |       |
| coshl (long double)  | Bounded | pending | pending | ccm::cosh<long double>  |       |
| sinhf (binary32)     | Bounded | pending | pending | ccm::sinh<float>        |       |
| sinh (binary64)      | Bounded | pending | pending | ccm::sinh<double>       |       |
| sinhl (long double)  | Bounded | pending | pending | ccm::sinh<long double>  |       |
| tanhf (binary32)     | Bounded | pending | pending | ccm::tanh<float>        |       |
| tanh (binary64)      | Bounded | pending | pending | ccm::tanh<double>       |       |
| tanhl (long double)  | Bounded | pending | pending | ccm::tanh<long double>  |       |

### Nearest integer

| Function  | Class | Max ULP | Avg ULP | Notes |
|-----------|-------|---------|---------|-------|
| ceil      | Exact | 0       | 0       |       |
| floor     | Exact | 0       | 0       |       |
| nearbyint | Exact | 0       | 0       |       |
| rint      | Exact | 0       | 0       |       |
| round     | Exact | 0       | 0       |       |
| trunc     | Exact | 0       | 0       |       |

### Power

| Variant              | Class             | Max ULP | Avg ULP | Tested kernel                              | Notes                                                                                                                              |
|----------------------|-------------------|---------|---------|--------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------|
| cbrtf (binary32)     | Bounded           | pending | pending | ccm::_internal::gen::cbrt_gen<float>       |                                                                                                                                    |
| cbrt (binary64)      | Bounded           | pending | pending | ccm::_internal::gen::cbrt_gen<double>      |                                                                                                                                    |
| cbrtl (long double)  | Bounded           | pending | pending | ccm::_internal::gen::cbrt_gen<long double> |                                                                                                                                    |
| hypotf (binary32)    | Bounded           | pending | pending | ccm::hypot<float>                          | The public MPFR sweep records maximum error separately.                                                                            |
| hypot (binary64)     | Bounded           | pending | pending | ccm::hypot<double>                         |                                                                                                                                    |
| hypotl (long double) | Bounded           | pending | pending | ccm::hypot<long double>                    |                                                                                                                                    |
| powf (binary32)      | Bounded           | pending | pending | ccm::_internal::gen::pow_gen<float>        | Binary, so sampled over the finite-result band and broad bit patterns rather than exhaustive. See the pow campaign appendix below. |
| pow (binary64)       | Bounded           | pending | pending | ccm::_internal::gen::pow_gen<double>       |                                                                                                                                    |
| powl (long double)   | Bounded           | pending | pending | ccm::_internal::gen::pow_gen<long double>  |                                                                                                                                    |
| sqrtf (binary32)     | Correctly rounded | pending | pending | ccm::_internal::gen::sqrt_gen<float>       | Correctly rounded by IEEE 754.                                                                                                     |
| sqrt (binary64)      | Correctly rounded | pending | pending | ccm::_internal::gen::sqrt_gen<double>      |                                                                                                                                    |
| sqrtl (long double)  | Correctly rounded | pending | pending | ccm::_internal::gen::sqrt_gen<long double> |                                                                                                                                    |

### Special functions

| Function       | Class           | Max ULP  | Avg ULP  | Notes |
|----------------|-----------------|----------|----------|-------|
| assoc_laguerre | Not implemented | not impl | not impl |       |
| assoc_legendre | Not implemented | not impl | not impl |       |
| beta           | Not implemented | not impl | not impl |       |
| comp_ellint_1  | Not implemented | not impl | not impl |       |
| comp_ellint_2  | Not implemented | not impl | not impl |       |
| comp_ellint_3  | Not implemented | not impl | not impl |       |
| cyl_bessel_i   | Not implemented | not impl | not impl |       |
| cyl_bessel_j   | Not implemented | not impl | not impl |       |
| cyl_bessel_k   | Not implemented | not impl | not impl |       |
| cyl_neumann    | Not implemented | not impl | not impl |       |
| ellint_1       | Not implemented | not impl | not impl |       |
| ellint_2       | Not implemented | not impl | not impl |       |
| ellint_3       | Not implemented | not impl | not impl |       |
| expint         | Not implemented | not impl | not impl |       |
| hermite        | Not implemented | not impl | not impl |       |
| laguerre       | Not implemented | not impl | not impl |       |
| legendre       | Not implemented | not impl | not impl |       |
| riemann_zeta   | Not implemented | not impl | not impl |       |
| sph_bessel     | Not implemented | not impl | not impl |       |
| sph_legendre   | Not implemented | not impl | not impl |       |
| sph_neumann    | Not implemented | not impl | not impl |       |

### Trigonometric

| Variant              | Class   | Max ULP | Avg ULP | Tested kernel                                | Notes                                                   |
|----------------------|---------|---------|---------|----------------------------------------------|---------------------------------------------------------|
| acosf (binary32)     | Bounded | pending | pending | ccm::_internal::impl::acos_impl<float>       |                                                         |
| acos (binary64)      | Bounded | pending | pending | ccm::_internal::impl::acos_impl<double>      |                                                         |
| acosl (long double)  | Bounded | pending | pending | ccm::_internal::impl::acos_impl<long double> |                                                         |
| asinf (binary32)     | Bounded | pending | pending | ccm::_internal::impl::asin_impl<float>       |                                                         |
| asin (binary64)      | Bounded | pending | pending | ccm::_internal::impl::asin_impl<double>      |                                                         |
| asinl (long double)  | Bounded | pending | pending | ccm::_internal::impl::asin_impl<long double> |                                                         |
| atanf (binary32)     | Bounded | pending | pending | ccm::_internal::impl::atan_impl<float>       |                                                         |
| atan (binary64)      | Bounded | pending | pending | ccm::_internal::impl::atan_impl<double>      |                                                         |
| atanl (long double)  | Bounded | pending | pending | ccm::_internal::impl::atan_impl<long double> |                                                         |
| atan2f (binary32)    | Bounded | pending | pending | ccm::atan2<float>                            | The public MPFR sweep records maximum error separately. |
| atan2 (binary64)     | Bounded | pending | pending | ccm::atan2<double>                           |                                                         |
| atan2l (long double) | Bounded | pending | pending | ccm::atan2<long double>                      |                                                         |
| cosf (binary32)      | Bounded | pending | pending | ccm::_internal::gen::cos_gen<float>          |                                                         |
| cos (binary64)       | Bounded | pending | pending | ccm::_internal::gen::cos_gen<double>         |                                                         |
| cosl (long double)   | Bounded | pending | pending | ccm::_internal::gen::cos_gen<long double>    |                                                         |
| sinf (binary32)      | Bounded | pending | pending | ccm::_internal::gen::sin_gen<float>          |                                                         |
| sin (binary64)       | Bounded | pending | pending | ccm::_internal::gen::sin_gen<double>         |                                                         |
| sinl (long double)   | Bounded | pending | pending | ccm::_internal::gen::sin_gen<long double>    |                                                         |
| tanf (binary32)      | Bounded | pending | pending | ccm::_internal::gen::tan_gen<float>          |                                                         |
| tan (binary64)       | Bounded | pending | pending | ccm::_internal::gen::tan_gen<double>         |                                                         |
| tanl (long double)   | Bounded | pending | pending | ccm::_internal::gen::tan_gen<long double>    |                                                         |

### Miscellaneous

| Variant               | Class   | Max ULP | Avg ULP | Tested kernel                            | Notes                                                                                                               |
|-----------------------|---------|---------|---------|------------------------------------------|---------------------------------------------------------------------------------------------------------------------|
| erff (binary32)       | Bounded | pending | pending | ccm::erf<float>                          |                                                                                                                     |
| erf (binary64)        | Bounded | pending | pending | ccm::erf<double>                         |                                                                                                                     |
| erfl (long double)    | Bounded | pending | pending | ccm::erf<long double>                    |                                                                                                                     |
| erfcf (binary32)      | Bounded | pending | pending | ccm::erfc<float>                         |                                                                                                                     |
| erfc (binary64)       | Bounded | pending | pending | ccm::erfc<double>                        |                                                                                                                     |
| erfcl (long double)   | Bounded | pending | pending | ccm::erfc<long double>                   |                                                                                                                     |
| tgammaf (binary32)    | Bounded | pending | pending | ccm::_internal::impl::gamma_float_impl   | Listed as gamma in earlier status docs.                                                                             |
| tgamma (binary64)     | Bounded | pending | pending | ccm::_internal::impl::gamma_double_impl  |                                                                                                                     |
| tgammal (long double) | Bounded | pending | pending | ccm::tgamma<long double>                 |                                                                                                                     |
| lerp (binary32)       | Bounded | pending | pending |                                          | Ternary argument, and a C++ template with no f or l suffix variant. Measurement is pending a ternary sweep harness. |
| lerp (binary64)       | Bounded | pending | pending |                                          |                                                                                                                     |
| lerp (long double)    | Bounded | pending | pending |                                          |                                                                                                                     |
| lgammaf (binary32)    | Bounded | pending | pending | ccm::_internal::impl::lgamma_float_impl  |                                                                                                                     |
| lgamma (binary64)     | Bounded | pending | pending | ccm::_internal::impl::lgamma_double_impl |                                                                                                                     |
| lgammal (long double) | Bounded | pending | pending | ccm::lgamma<long double>                 |                                                                                                                     |

<!-- END GENERATED -->
