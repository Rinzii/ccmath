## Rounding Status

We only list functions whose results can depend on the rounding mode.
An x means we test that mode at runtime. A blank means we haven't verified test coverage.

| Feature   | FE_TONEAREST? | FE_UPWARD? | FE_DOWNWARD? | FE_TOWARDZERO? | Notes?                                                                      |
|-----------|---------------|------------|--------------|----------------|-----------------------------------------------------------------------------|
| fdim      | x             | x          | x            | x              | [Overflow](../tests/src/math/basic/fdim_test.cpp)                           |
| fma       | x             | x          | x            | x              | [Float and double against MPFR](../tests/shared/oracle/mpfr_fma_common.hpp) |
| exp       | x             | x          | x            | x              | Generic float and double.                                                   |
| exp2      | x             | x          | x            | x              | Generic double.                                                             |
| expm1     | x             | x          | x            | x              | Generic double.                                                             |
| log       | x             | x          | x            | x              | Generic float and double.                                                   |
| log1p     | x             | x          | x            | x              | Generic double.                                                             |
| log2      | x             | x          | x            | x              | Generic double.                                                             |
| log10     | x             | x          | x            | x              | Generic double.                                                             |
| logaddexp | x             | x          | x            | x              | [All three types against MPFR](../tests/shared/oracle/mpfr_logaddexp.cpp)  |
| ldexp     | x             | x          | x            | x              | [Underflow and overflow](../tests/src/math/fmanip/ldexp_test.cpp)           |
| scalbn    | x             | x          | x            | x              | Includes the shared implementation for scalbln.                             |
| nearbyint | x             | x          | x            | x              | [Float and double](../tests/conformance/rounding_conformance_test.cpp)      |
| rint      | x             | x          | x            | x              | Float and double.                                                           |
| cbrt      | x             | x          | x            | x              | Generic double.                                                             |
| hypot     | x             | x          | x            | x              | [Generic overflow cases](../tests/src/math/power/hypot_cbrt_test.cpp)        |
| pow       | x             | x          | x            | x              | [Float and double against MPFR and CORE-MATH](../tests/rigorous/README.md)  |
| sqrt      | x             | x          | x            | x              | Generic float and double.                                                   |
| acos      | x             | x          | x            | x              | Generic double.                                                             |
| asin      | x             | x          | x            | x              | Generic double.                                                             |
| atan      | x             | x          | x            | x              | Generic double.                                                             |
| atan2     |               |            |              |                |                                                                             |
| cos       | x             | x          | x            | x              | Generic double.                                                             |
| sin       | x             | x          | x            | x              | Generic float and double.                                                   |
| tan       | x             | x          | x            | x              | Generic double.                                                             |
| gamma     | x             | x          | x            | x              | Generic tgamma for float and double.                                        |
| lerp      |               |            |              |                |                                                                             |
| lgamma    | x             | x          | x            | x              | [Generic and public float and double](../tests/src/math/misc/lgamma_test.cpp). |

If you're comparing [measured errors](ULP_STATUS.md#accuracy-by-function), also check [which implementation each test calls](../tests/cmake/OracleCampaignRegistry.cmake).
For example, our MPFR tests for pow call the public function. Our CORE-MATH tests call the generic implementation with finite, regular inputs.

## Unresolved rounding

Set <code>CCMATH_EXIT_ON_ROUNDING_FAILURE=ON</code> in CMake or define <code>CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE</code> before including CCMath.
The option is off by default and works independently of deterministic mode.

CCMath calls <code>std::exit(EXIT_FAILURE)</code> when it detects that it cannot determine the correct rounding after all retries.
Hosted builds print a diagnostic to <code>stderr</code> first. A call that reaches this point cannot be a constant expression.

This applies across the library, including when the host reports an unknown rounding mode.
The <code>float</code> and <code>double</code> power functions bypass compiler builtins and check whether both ends of the final 256-bit interval round to the same value.

Inexact results, domain errors, overflow and underflow do not trigger an exit on their own.
Functions without a final rounding check can still return a misrounded result.
