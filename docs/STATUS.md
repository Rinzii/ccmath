## Implementation Progress (Modules)

For each module, we list the percentage of [functions](#implementation-progress-functions) available through the public API.
We count each row once, including functions from [C23](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3220.pdf#page=492).

| Module                       | % done   | Notes?                                                    |
|------------------------------|----------|-----------------------------------------------------------|
| Basic                        | 52.9     | Includes abs, labs and llabs under fabs.                  |
| Compare                      | 70.6     | Includes the classification and comparison macros in C23. |
| Exponential                  | 50       |                                                           |
| Float Manipulation           | 91.7     | Includes scalbln under scalbn.                            |
| Hyperbolic                   | 100      |                                                           |
| Nearest                      | 40       |                                                           |
| Power                        | 44.4     |                                                           |
| Special Functions            | 0        |                                                           |
| Trigonometric                | 50       |                                                           |
| Misc Functions               | 60       | Includes tgamma under gamma.                              |
| Narrowing                    | 0        | Each row groups the variants of one operation.            |
| **Total Library Completion** | **47.8** |                                                           |

> Last Updated: December 21, 2026

## Implementation Progress (Functions)

We group the float, double, and long double overloads together. If an overload is missing, we list it under **TODO**.
You can also check [which rounding modes we test](ROUNDING_STATUS.md) and [how much error we measured](ULP_STATUS.md).

| Feature               | % done | TODO                                                                         |
|-----------------------|--------|------------------------------------------------------------------------------|
| fabs                  | 100    |                                                                              |
| fdim                  | 100    |                                                                              |
| fma                   | 100    | Extend testing on x86-64.                                                    |
| (f)max                | 100    |                                                                              |
| (f)min                | 100    | Add fminf and fminl.                                                         |
| remainder             | 100    |                                                                              |
| remquo                | 100    |                                                                              |
| nan                   | 100    | Check NaN handling on platforms without IEEE 754 support.                    |
| fmod                  | 100    |                                                                              |
| fmaximum              | 0      |                                                                              |
| fmaximum_mag          | 0      |                                                                              |
| fmaximum_num          | 0      |                                                                              |
| fmaximum_mag_num      | 0      |                                                                              |
| fminimum              | 0      |                                                                              |
| fminimum_mag          | 0      |                                                                              |
| fminimum_num          | 0      |                                                                              |
| fminimum_mag_num      | 0      |                                                                              |
| fpclassify            | 100    |                                                                              |
| isfinite              | 100    |                                                                              |
| isgreater             | 100    |                                                                              |
| isgreaterequal        | 100    |                                                                              |
| isinf                 | 100    |                                                                              |
| isless                | 100    |                                                                              |
| islessequal           | 100    |                                                                              |
| islessgreater         | 100    |                                                                              |
| isnan                 | 100    |                                                                              |
| isnormal              | 100    |                                                                              |
| isunordered           | 100    |                                                                              |
| signbit               | 100    |                                                                              |
| iscanonical           | 0      |                                                                              |
| issignaling           | 0      |                                                                              |
| issubnormal           | 0      |                                                                              |
| iszero                | 0      |                                                                              |
| iseqsig               | 0      |                                                                              |
| exp                   | 100    |                                                                              |
| exp2                  | 100    |                                                                              |
| expm1                 | 100    |                                                                              |
| log                   | 100    |                                                                              |
| log1p                 | 100    |                                                                              |
| log2                  | 100    |                                                                              |
| log10                 | 100    |                                                                              |
| exp10                 | 0      |                                                                              |
| exp10m1               | 0      |                                                                              |
| exp2m1                | 0      |                                                                              |
| llogb                 | 0      |                                                                              |
| log10p1               | 0      |                                                                              |
| log2p1                | 0      |                                                                              |
| logp1                 | 0      | Add the C23 name for log1p.                                                  |
| copysign              | 100    |                                                                              |
| frexp                 | 100    |                                                                              |
| ilogb                 | 100    |                                                                              |
| ldexp                 | 100    |                                                                              |
| logb                  | 100    |                                                                              |
| modf                  | 100    |                                                                              |
| nextafter             | 100    |                                                                              |
| nexttoward            | 100    |                                                                              |
| scalbn                | 100    | Improve performance for long double.                                         |
| nextup                | 100    |                                                                              |
| nextdown              | 100    |                                                                              |
| canonicalize          | 0      |                                                                              |
| acosh                 | 100    |                                                                              |
| asinh                 | 100    |                                                                              |
| atanh                 | 100    |                                                                              |
| cosh                  | 100    |                                                                              |
| sinh                  | 100    |                                                                              |
| tanh                  | 100    |                                                                              |
| ceil                  | 100    |                                                                              |
| floor                 | 100    |                                                                              |
| nearbyint             | 100    |                                                                              |
| rint                  | 100    |                                                                              |
| round                 | 100    |                                                                              |
| trunc                 | 100    |                                                                              |
| lrint                 | 0      |                                                                              |
| llrint                | 0      |                                                                              |
| lround                | 0      |                                                                              |
| llround               | 0      |                                                                              |
| roundeven             | 0      |                                                                              |
| fromfp                | 0      |                                                                              |
| ufromfp               | 0      |                                                                              |
| fromfpx               | 0      |                                                                              |
| ufromfpx              | 0      |                                                                              |
| cbrt                  | 100    |                                                                              |
| hypot                 | 100    |                                                                              |
| pow                   | 100    | Complete the binary64 proof and validate powl on extended precision formats. |
| sqrt                  | 100    |                                                                              |
| compoundn             | 0      |                                                                              |
| pown                  | 0      |                                                                              |
| powr                  | 0      |                                                                              |
| rootn                 | 0      |                                                                              |
| rsqrt                 | 0      |                                                                              |
| assoc_laguerre        | 0      |                                                                              |
| assoc_legendre        | 0      |                                                                              |
| beta                  | 0      |                                                                              |
| comp_ellint_1         | 0      |                                                                              |
| comp_ellint_2         | 0      |                                                                              |
| comp_ellint_3         | 0      |                                                                              |
| cyl_bessel_i          | 0      |                                                                              |
| cyl_bessel_j          | 0      |                                                                              |
| cyl_bessel_k          | 0      |                                                                              |
| cyl_neumann           | 0      |                                                                              |
| ellint_1              | 0      |                                                                              |
| ellint_2              | 0      |                                                                              |
| ellint_3              | 0      |                                                                              |
| expint                | 0      |                                                                              |
| hermite               | 0      |                                                                              |
| laguerre              | 0      |                                                                              |
| legendre              | 0      |                                                                              |
| riemann_zeta          | 0      |                                                                              |
| sph_bessel            | 0      |                                                                              |
| sph_legendre          | 0      |                                                                              |
| sph_neumann           | 0      |                                                                              |
| acos                  | 100    |                                                                              |
| asin                  | 100    |                                                                              |
| atan                  | 100    |                                                                              |
| atan2                 | 100    |                                                                              |
| cos                   | 100    |                                                                              |
| sin                   | 100    |                                                                              |
| tan                   | 100    |                                                                              |
| acospi                | 0      |                                                                              |
| asinpi                | 0      |                                                                              |
| atanpi                | 0      |                                                                              |
| atan2pi               | 0      |                                                                              |
| cospi                 | 0      |                                                                              |
| sinpi                 | 0      |                                                                              |
| tanpi                 | 0      |                                                                              |
| erf                   | 100    |                                                                              |
| erfc                  | 100    |                                                                              |
| gamma                 | 100    |                                                                              |
| lerp                  | 100    |                                                                              |
| lgamma                | 100    |                                                                              |
| fadd, faddl, daddl    | 0      |                                                                              |
| fsub, fsubl, dsubl    | 0      |                                                                              |
| fmul, fmull, dmull    | 0      |                                                                              |
| fdiv, fdivl, ddivl    | 0      |                                                                              |
| ffma, ffmal, dfmal    | 0      |                                                                              |
| fsqrt, fsqrtl, dsqrtl | 0      |                                                                              |

> Last Updated: December 21, 2026

For [narrowing operations](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3220.pdf#page=287), the prefix gives the result type.
