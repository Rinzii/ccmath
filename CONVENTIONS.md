# CCMath conventions

See [CONTRIBUTING.md](CONTRIBUTING.md) for the project tenets, our accuracy requirements, and information on our standard PR workflow.

## Project layout

Public headers are grouped by math family. You can include `pow` through the umbrella header, the power family header, or its own header.

```text
include/ccmath/
  ccmath.hpp                umbrella header
  math/power.hpp            power family header
  math/power/pow.hpp        public pow, powf and powl overloads
  math/power/__pow/         private implementation and tables for pow
  __internal/               shared implementation
  ext/                      experimental extension headers
```

## Dispatch

The public header owns the overloads, argument promotion, and the choice between constant evaluation and runtime.
For example, [pow.hpp](include/ccmath/math/power/pow.hpp) uses a [generic kernel](include/ccmath/math/power/__pow/kernel.hpp) during constant evaluation and checks whether it can fold a builtin. 
At runtime its [policy](include/ccmath/math/power/__pow/policy.hpp) selects the implementation for the active rounding mode.

## Standards conformance

Follow the C and C++ requirements for each standard math function.

- Promote mixed arithmetic arguments as the standard requires. For example, `ccm::pow(2, 3.0)` converts the integer to `double`.
- Follow IEEE 754 and Annex F for NaN propagation, signed zero, and infinities.
- Match the supported compilers where the standard leaves a result implementation-defined.
- Follow the C `math_errhandling` model so callers can keep their `errno` and floating-point exception checks. See [Errors and rounding](#errors-and-rounding).
- Keep the same API for constant expressions and runtime calls.

## Namespaces

Standard math functions live in `ccm`, experimental helpers in [`ccm::ext`](include/ccmath/ext), and implementation details in `ccm::_internal`.

## Naming and macros

Names follow `<cmath>` and the surrounding code.

| Kind                | Style                                                        | Examples                      |
|---------------------|--------------------------------------------------------------|-------------------------------|
| Functions           | snake_case                                                   | `pow`, `pow_gen`              |
| Types               | PascalCase                                                   | `FPBits`, `NormalizedFloat`   |
| Aliases             | snake_case with a `_t` suffix                                | `fp_bits_t`, `half_width_t`   |
| Template parameters | `T` for the primary type, descriptive PascalCase otherwise   | `Integer`, `Real`             |

Public, versioning, and compiler configuration macros use the `CCMATH_` prefix. Internal macros and the `CCM_CONFIG_*` flags use `CCM_`. Do not add other prefixes.

## Support utilities

Check [shared support](include/ccmath/__internal/support) before writing a low-level utility.
Use [FPBits](include/ccmath/__internal/support/fp/fp_bits.hpp) for floating-point fields and special values.
Use our [is_constant_evaluated](include/ccmath/__internal/support/is_constant_evaluated.hpp) because the standard one needs C++20.

## Errors and rounding

Report domain, pole, and range errors through the [floating-point environment helpers](include/ccmath/__internal/support/fenv/fenv_support.hpp). 
`set_errno_if_required` and `raise_except_if_required` in `ccm::_internal::support::fenv` respect the build configuration and skip error reporting during constant evaluation.

Kernels honor all four IEEE rounding modes at runtime. 
Read the active mode and adjust the bit work or the final rounding around it. Do not call `fesetround` inside a kernel and do not use `#pragma STDC FENV_ACCESS`.

Under `include/`, use the `CCM_FE_*` macros from [host_fenv.hpp](include/ccmath/__internal/support/fenv/host_fenv.hpp) for rounding modes and exception flags (`CCM_FE_UPWARD`, `CCM_FE_INEXACT`). 
The standard `FE_*` names are not available when fenv is disabled. Tests though can still keep using the standard names.

Our accuracy target and documented compromise are in [CONTRIBUTING.md](CONTRIBUTING.md#accuracy-and-rounding-goals).

## File conventions

Make sure each header opens with the SPDX license block (Apache-2.0 WITH LLVM-exception) and `#pragma once`. 
Also, include project headers first as quoted paths from the include root (`"ccmath/..."`) followed by standard headers in angle brackets.

Do not include `<cmath>` under the include tree. Use the function's private headers or the shared math utilities.

## C++ usage

- C++17 is the minimum. Gate any newer feature on the standard it needs, not on what a given compiler accepts.
- Use C++ casts only (`static_cast`, `reinterpret_cast`, `const_cast`, `bit_cast`).
- Otherwise write ordinary modern C++. Use the `_v` and `_t` aliases, `enum class`, `using` over `typedef`, and brace initialization.
- Mark internal helpers and accessors `[[nodiscard]]`. Leave it off the public entry points because they mirror the unmarked `<cmath>` signatures.
- Use the [predef wrappers](include/ccmath/__internal/predef) for compiler and platform checks, attributes, and branch hints.
- Everything builds clean under `-Werror` with aggressive warnings.

## Comments

Document public entry points with Doxygen's `\brief`, `\param` or `\tparam`, and `\return` commands. Use the backslash form throughout.

Use implementation comments to explain a constraint, a tradeoff, or why a function trusts or avoids a builtin.
See [pow.hpp](include/ccmath/math/power/pow.hpp) for examples.

## Formatting

Before pushing please run [lint.sh](lint.sh) or [lint.bat](lint.bat).

## Build systems

CMake is our primary build system. Meson and Premake are provided as self-contained alternative options for consumers.
Library options are declared once in [BuildManifest.cmake](cmake/config/BuildManifest.cmake) also.
