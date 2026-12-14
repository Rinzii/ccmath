# CCMath conventions

## Making changes

Keep related code together across the library, tests, tools, and documentation. Give each decision one home.
Use the same names for the same concepts. A contributor should be able to [add a file](CONTRIBUTING.md#adding-files)
by following a neighboring example without tracking down lists of filenames.

Choose defaults that work for the common case. Keep platform exceptions next to the code that needs them.
When a command fails, name the file or setting to fix.

## Project layout

Standard math functions live in `ccm`. Group their headers by family and keep code specific to one function beside its public header.
Non-standard extension functions belong in [`ccm::ext`](include/ccmath/ext).

```text
include/ccmath/
  ccmath.hpp          umbrella header
  math/trig.hpp       trigonometric family
  math/trig/sin.hpp   public sine functions
  math/trig/__sin/    private sine implementation
```

Put shared code under [`__internal/`](include/ccmath/__internal). Use `ccm::_internal` for implementation details.

| Folder                                          | What belongs there                                                                                                                                                       |
|-------------------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| [`config/`](include/ccmath/__internal/config)   | Compiler and target configuration, including CPU features and the format of `long double`.                                                                               |
| [`math/`](include/ccmath/__internal/math)       | Shared math kernels, lookup tables, and dispatch code. For example, sine and cosine share [range reduction](include/ccmath/__internal/math/trig/sincos_double_impl.hpp). |
| [`predef/`](include/ccmath/__internal/predef)   | Macros that wrap compiler-specific features such as attributes, builtin checks, and branch hints.                                                                        |
| [`support/`](include/ccmath/__internal/support) | Common operations such as polynomial evaluation. `fp/` contains `FPBits` and floating-point arithmetic. `fenv/` handles rounding modes and exception flags.              |
| [`types/`](include/ccmath/__internal/types)     | Internal numeric types such as `BigInt` and `DoubleDouble`.                                                                                                              |

## Dispatch

Handle the argument conversions required by `<cmath>` in the public overload. If a function needs a different implementation during constant evaluation, select
it with our C++17 [`is_constant_evaluated()`](include/ccmath/__internal/support/is_constant_evaluated.hpp) helper.

## Errors and rounding

Follow IEEE 754 and C Annex F for NaN propagation, signed zero, and infinities. For implementation-defined results, follow the compiler you're building with.
Report domain, pole, and range errors through [`set_errno_if_required` and `raise_except_if_required`](include/ccmath/__internal/support/fenv/fenv_support.hpp).
These helpers honor the build's `errno` and floating-point exception settings.

Leave the caller's rounding mode in effect. Do not call `fesetround` inside a kernel or use `#pragma STDC FENV_ACCESS`.
If a function doesn't yet round correctly in all four IEEE
modes, [document its supported modes and tested error bound](CONTRIBUTING.md#accuracy-and-rounding-goals).

Library headers use [`CCM_FE_*`](include/ccmath/__internal/support/fenv/host_fenv.hpp) for rounding modes and exception flags so they compile with `fenv`
disabled. Tests can use `FE_*`.

## Headers and C++

Include CCMath headers using quoted paths relative to the current header, followed by standard headers in angle brackets.
Keep the Apache-2.0 WITH LLVM-exception SPDX block and pragma once at the top of each header. Do not include the standard cmath header in library headers.

Guard newer language features so the headers still compile as C++17. Mark internal helpers and accessors `[[nodiscard]]` and omit it on public math functions.

Use named casts for conversions and `bit_cast` for bit patterns. Prefer `enum class`, `using` aliases, brace initialization, and the `_v` and `_t` forms of type
traits.

## Naming and macros

Use `snake_case` for functions, `PascalCase` for types, and `snake_case_t` for aliases. Use `T` for the primary type parameter and descriptive names like
`Integer` for the others.

Prefix public, version, and compiler configuration macros with `CCMATH_`. Internal macros use `CCM_`, including the `CCM_CONFIG_*` build flags.

## Comments

Document public functions with Doxygen's `\brief`, `\param`, `\tparam`, and `\return` commands as needed.
When a kernel needs a workaround, leave a short comment saying which inputs or compiler behavior require it.

## Build and lint

Keep [the headers](include/ccmath) usable on their own. Define defaults there and expose build options in
[library.json](packaging/library.json). [Regenerate the build files](CONTRIBUTING.md#library-build-files) after changing an option.
Before pushing, [build with warnings as errors](CONTRIBUTING.md#build-from-the-command-line) and run the same checks as CI.

```sh
bash tools/ensure_format.sh
bash tools/run_clang_tidy.sh
```

The [clang-tidy script](tools/run_clang_tidy.sh) uses the ninja-clang-debug preset by default. For another build, pass its compile_commands.json path.
