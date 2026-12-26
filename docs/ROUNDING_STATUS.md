## Rounding Status

An x marks a runtime check against an expected result for that mode.
A blank means we have no such coverage listed. Passing a sampled check
does not prove correct rounding for all inputs.

The [public MPFR sweep](../tests/shared/oracle/mpfr_public.cpp) covers
float, double, and long double, including scaling across the normal and subnormal boundary.

| Function  | Nearest       | Upward     | Downward     | Toward zero    | Coverage                                                                                   |
|-----------|---------------|------------|--------------|----------------|--------------------------------------------------------------------------------------------|
| fdim      | x             | x          | x            | x              | [Overflow](../tests/src/math/basic/fdim_test.cpp)                                          |
| fma       | x             | x          | x            | x              | [Float and double against MPFR](../tests/shared/oracle/mpfr_fma_common.hpp)                |
| exp       | x             | x          | x            | x              | Public sweep and generic float and double.                                                 |
| exp2      | x             | x          | x            | x              | Public sweep and generic double.                                                           |
| expm1     | x             | x          | x            | x              | Public sweep.                                                                              |
| log       | x             | x          | x            | x              | Public sweep.                                                                              |
| log1p     | x             | x          | x            | x              | Public sweep.                                                                              |
| log2      | x             | x          | x            | x              | Public sweep.                                                                              |
| log10     | x             | x          | x            | x              | Public sweep.                                                                              |
| logaddexp | x             | x          | x            | x              | [All three types against MPFR](../tests/shared/oracle/mpfr_logaddexp.cpp)                  |
| ldexp     | x             | x          | x            | x              | Public sweep and [range boundaries](../tests/src/math/fmanip/ldexp_test.cpp).              |
| scalbn    | x             | x          | x            | x              | Public sweep, including scalbln and both exponent widths.                                  |
| nearbyint | x             | x          | x            | x              | [Integral rounding](../tests/shared/oracle/mpfr_rounding.cpp) and exception flags.         |
| rint      | x             | x          | x            | x              | [Integral rounding](../tests/shared/oracle/mpfr_rounding.cpp) and exception flags.         |
| cbrt      | x             | x          | x            | x              | Public sweep.                                                                              |
| hypot     | x             | x          | x            | x              | Public sweep and [two and three operands](../tests/shared/oracle/mpfr_hypot.cpp).          |
| pow       | x             | x          | x            | x              | Public sweep and [power campaigns](../tests/rigorous/README.md).                           |
| sqrt      | x             | x          | x            | x              | Public sweep and [packed inputs](../tests/shared/oracle/mpfr_packed_sqrt.cpp).             |
| acos      | x             | x          | x            | x              | Public sweep.                                                                              |
| asin      | x             | x          | x            | x              | Public sweep.                                                                              |
| atan      | x             | x          | x            | x              | Public sweep.                                                                              |
| atan2     | x             | x          | x            | x              | Public sweep and [quadrant boundaries](../tests/shared/oracle/mpfr_atan.cpp).              |
| cos       | x             | x          | x            | x              | Public sweep and [range reduction](../tests/shared/oracle/mpfr_sincos.cpp).                |
| sin       | x             | x          | x            | x              | Public sweep and [range reduction](../tests/shared/oracle/mpfr_sincos.cpp).                |
| tan       | x             | x          | x            | x              | Public sweep and [float and double against MPFR](../tests/shared/oracle/mpfr_tangent.cpp). |
| sinh      | x             | x          | x            | x              | Public sweep.                                                                              |
| cosh      | x             | x          | x            | x              | Public sweep.                                                                              |
| tanh      | x             | x          | x            | x              | Public sweep.                                                                              |
| asinh     | x             | x          | x            | x              | Public sweep.                                                                              |
| acosh     | x             | x          | x            | x              | Public sweep.                                                                              |
| atanh     | x             | x          | x            | x              | Public sweep.                                                                              |
| erf       | x             | x          | x            | x              | [MPFR, including tiny inputs](../tests/shared/oracle/mpfr_erf.cpp).                        |
| erfc      | x             | x          | x            | x              | [MPFR, including the positive tail](../tests/shared/oracle/mpfr_erf.cpp).                  |
| tgamma    | x             | x          | x            | x              | Public sweep and generic float and double.                                                 |
| lerp      |               |            |              |                |                                                                                            |
| lgamma    | x             | x          | x            | x              | Public sweep and [gamma boundaries](../tests/src/math/misc/lgamma_test.cpp).               |

If you're comparing [measured errors](ULP_STATUS.md#accuracy-by-function), also check [which implementation each test calls](../tests/cmake/OracleCampaignRegistry.cmake).
For example, our MPFR tests for pow call the public function. Our CORE-MATH tests call the generic implementation with finite, regular inputs.

## Unresolved rounding

Set <code>CCMATH_EXIT_ON_ROUNDING_FAILURE=ON</code> in CMake or define <code>CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE</code> before including CCMath.
The option is off by default and works independently of deterministic mode.

CCMath calls <code>std::exit(EXIT_FAILURE)</code> when it detects that it cannot determine the correct rounding after all retries.
Hosted builds print a diagnostic to <code>stderr</code> first. A call that reaches this point cannot be a constant expression.

This applies across the library, including when the host reports an unknown rounding mode.
The <code>float</code> and <code>double</code> power functions check whether both ends of the final 256-bit interval round to the same value.

Inexact results, domain errors, overflow and underflow do not trigger an exit on their own.
Functions without a final rounding check can still return a misrounded result.
