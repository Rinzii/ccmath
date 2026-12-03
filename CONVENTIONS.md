# CCMath conventions

For project tenets, the accuracy policy, and the PR workflow, see [CONTRIBUTING.md](CONTRIBUTING.md).

## Project layout

Public headers are grouped by math family. To use pow, you can include the umbrella header, the power family header or
the function header. The private implementation sits beside pow.hpp.

```text
include/ccmath/
  ccmath.hpp                umbrella header
  math/power.hpp            power family header
  math/power/pow.hpp        public pow, powf and powl overloads
  math/power/__pow/         private implementation and tables for pow
  __internal/               shared implementation
  ext/                      experimental extension headers
```

Name the private directory after the public header, with two leading underscores. Put shared code under
[__internal](include/ccmath/__internal). For example, sine and cosine share [argument reduction and tables](include/ccmath/__internal/math/trig).

## Dispatch

Keep overloads, argument promotion, and the choice between constant evaluation and runtime in the public header.
For example, [pow.hpp](include/ccmath/math/power/pow.hpp) uses a [generic kernel](include/ccmath/math/power/__pow/kernel.hpp)
and checks whether it can fold a builtin during constant evaluation. Its [runtime policy](include/ccmath/math/power/__pow/policy.hpp)
selects the implementation for the active rounding mode. Add private headers as the function needs them.

## Standards conformance

Follow the C and C++ requirements for each standard math function, including its behavior on edge cases.

Promote mixed arithmetic arguments as the standard requires. For example, ccm::pow(2, 3.0) converts the integer to double.
Follow IEEE 754 and Annex F for NaN propagation, signed zero, and infinities. Match supported compilers where the standard
leaves results implementation-defined.

CCMath follows the C math_errhandling model so callers can keep their errno and floating-point exception checks.
See [Errors and rounding](#errors-and-rounding).
CCMath uses the same API for constant expressions and runtime calls.

## Namespaces

The standard math functions live in ccm. Experimental helpers live in [ccm::ext](include/ccmath/ext).
Use ccm::_internal for implementation details. Its namespaces are private and may change.

## Naming and macros

Names follow `<cmath>` and the surrounding code. Functions are snake_case (`pow`,
`pow_gen`), types PascalCase (`FPBits`, `NormalizedFloat`) and aliases snake_case
with a `_t` suffix (`fp_bits_t`, `half_width_t`). Template parameters are `T` for the
primary type, descriptive PascalCase otherwise (`Integer`, `Real`).

Macros use `CCMATH_` for public, versioning and compiler config. `CCM_` is for internal use and the `CCM_CONFIG_*` flags. No other prefixes. Leave a `TODO:`
only when a gap genuinely cannot be closed in the change.

## Support utilities

Check [shared support](include/ccmath/__internal/support) before writing a low-level utility.
Use [FPBits](include/ccmath/__internal/support/fp/fp_bits.hpp) for floating-point fields and special values.
Use [is_constant_evaluated](include/ccmath/__internal/support/is_constant_evaluated.hpp) in C++17.

## Errors and rounding

Report domain, pole and range errors through the [floating-point environment helpers](include/ccmath/__internal/support/fenv/fenv_support.hpp).
In ccm::_internal::support::fenv, set_errno_if_required and raise_except_if_required respect the build configuration and
skip error reporting during constant evaluation.

Kernels honor all four IEEE rounding modes at runtime so read the active mode and
adjust the bit work or the final rounding around it. Never call `fesetround` inside a kernel and do not use `#pragma STDC FENV_ACCESS`. The accuracy bar and the
documented-compromise policy are in
[CONTRIBUTING.md](CONTRIBUTING.md#accuracy-and-rounding-goals).

## File conventions

Each header opens with the SPDX license block (Apache-2.0 WITH LLVM-exception) and
`#pragma once`. Project headers come first, as quoted includes from the include
root (`"ccmath/..."`), then standard headers in angle brackets. No `<cmath>`
under the include tree. Use the function's private headers or the shared math utilities.

## C++ usage

C++17 is the minimum so gate any newer feature on the standard it needs, not on what
a given compiler accepts. Casts are C++-style only (`static_cast`, `reinterpret_cast`,
`const_cast`, `bit_cast`), never the C form. Otherwise it is ordinary modern C++: the
`_v` and `_t` aliases, `enum class`, `using` over `typedef` and brace initialization.

`[[nodiscard]]` goes on internal helpers and accessors, not the public entry points, which mirror the unmarked `<cmath>` signatures. Compiler and
platform checks go through the [predef wrappers](include/ccmath/__internal/predef) for compiler features, attributes and branch hints.
Everything builds clean under `-Werror` with aggressive warnings.

## Comments

Document public entry points with Doxygen's \brief, \param or \tparam, and \return commands. Use the backslash form throughout.

Use implementation comments to explain a constraint, a tradeoff, or why a function trusts or avoids a builtin. See pow.hpp for examples.

## Formatting

Use the project's [.clang-format](.clang-format). Before pushing, run [lint.sh](lint.sh) or [lint.bat](lint.bat) for clang-tidy.

## Build systems

CMake is the primary build. Meson and Premake are self-contained for consumers and
need no CMake configure first. Library options are declared once in
`cmake/config/BuildManifest.cmake` and flow to the secondary builds from there.
