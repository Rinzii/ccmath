# CCMath conventions

## Making changes

If you're [adding a function](CONTRIBUTING.md#adding-files), follow the naming conventions and layout of the other functions in that family.
The same goes for tests, tools, and documentation.

## Project layout

Put standard math functions in the ccm namespace and [extensions](include/ccmath/ext) in `ccm::ext`.
Group the headers by family. If only one function needs a helper or a platform-specific workaround, keep it next to that function's header.

Here's how we organize the headers for sin.

```text
include/ccmath/
  ccmath.hpp          umbrella header
  math/trig.hpp       trigonometric family
  math/trig/sin.hpp   public sine functions
  math/trig/__sin/    private sine implementation
```

If several functions use the same helper, put it under [__internal](include/ccmath/__internal) in the ccm::_internal namespace.
For example, sin and cos share the [range reduction code](include/ccmath/__internal/math/trig/sincos_double_impl.hpp).

| Folder                                       | What to put there                                                                                                                                                                                           |
|----------------------------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| [config](include/ccmath/__internal/config)   | Compiler and target settings, including CPU features and the format of long double.                                                                                                                         |
| [math](include/ccmath/__internal/math)       | Shared math kernels, lookup tables, and dispatch code.                                                                                                                                                      |
| [predef](include/ccmath/__internal/predef)   | Macros for compiler attributes, builtin checks, and branch hints.                                                                                                                                           |
| [support](include/ccmath/__internal/support) | Common operations such as polynomial evaluation, [floating-point arithmetic](include/ccmath/__internal/support/fp), and [access to the floating-point environment](include/ccmath/__internal/support/fenv). |
| [types](include/ccmath/__internal/types)     | Internal numeric types such as BigInt and DoubleDouble.                                                                                                                                                     |

## ABI

Keep the [public ABI](docs/ABI.md) stable across releases. Use CCM_BEGIN_NAMESPACE for public declarations
and CCM_BEGIN_INTERNAL_NAMESPACE for private code. Declare nested namespaces normally inside these blocks.
Keep implementation types out of public signatures.
Constrain mixed overloads with a defaulted type parameter. A constraint in the return type can change the symbol name.

[library.json](packaging/library.json) lists the build options and target features.
Give each option that changes a declaration or an inline definition a permanent ABI tag.
Use lowercase letters and digits starting with a letter. Names like p53 are reserved for long double precision.
Set the abi field to null only when an option leaves the interface, definition tokens and name lookup unchanged.
Keep the feature order and existing tags. Don't reuse a retired tag.
Leave the default symbol names unchanged when adding a disabled option.

The [template](packaging/configuration.hpp.in) emits conditional directives because
[macro expansion can't introduce them](https://wg21.link/cpp.rescan).
Each feature contributes a suffix or an empty argument. One [token paste](https://wg21.link/cpp.concat)
combines all the arguments so the preprocessor can't expand a partial name as a macro.
Keep the spaces around <code>##</code> and the extra macro expansion. Without them, the
traditional MSVC preprocessor can corrupt the namespace or drop the mismatch record.
The generator owns the formatting of configuration.hpp because clang-format removes those spaces.
The checked-in header works without the generator.

Run these checks with GCC or Clang after [regenerating the build files](CONTRIBUTING.md#library-build-files).

```sh
uv run --locked ccmath generate --all --check
python3 tests/independence/configuration.py
python3 tests/independence/abi.py
```

Review new symbols before adding them to
[the ABI 1 list](tests/independence/abi_v1.symbols). Keep existing entries. Cover type and layout changes in
[the C++ tests](tests/src/abi).

If a break is unavoidable, increment CCMATH_ABI_VERSION in [version.hpp](include/ccmath/version.hpp),
update the compatibility checks and explain the rebuild requirements in the release notes.

## Modules and numerical tables

Keep module exports in the matching [module](modules) .inc file. The individual modules and ccmath.all share these declarations.
Run <code>python3 tools/check_module.py</code> to compare them with the public headers.

Prefer handwritten code. Only generate a table when its coefficients need a numerical fit or high-precision arithmetic.
Run <code>python3 tools/generate.py --check</code> with Sollya and the [proof dependencies](.github/ci/requirements-proofs.txt).
If a fit changes, use the command in its header. See [build files](CONTRIBUTING.md#library-build-files) for packaging.

## Dispatch

In the public overload, handle any argument conversions required by cmath.
If you need a separate implementation for constant evaluation, use our C++17 [is_constant_evaluated()](include/ccmath/__internal/support/is_constant_evaluated.hpp) helper to select it.

## Errors and rounding

Follow IEEE 754 and Annex F of the C standard for NaN propagation, signed zero, and infinities.
If the result is implementation-defined, follow the behavior of the compiler you're using.

When an error sets errno and raises an exception, use [report_error](include/ccmath/__internal/support/fenv/fenv_support.hpp).

Leave the caller's rounding mode in effect. Don't call fesetround in a kernel or use `#pragma STDC FENV_ACCESS`.
If your function doesn't yet round correctly in all four modes, please [document the modes you support and the error bound you've tested](CONTRIBUTING.md#accuracy-and-rounding-goals).

In library headers, use the [CCM_FE_* macros](include/ccmath/__internal/support/fenv/host_fenv.hpp) for rounding modes and exception flags.
These macros also work when fenv is disabled. In tests, you can use the `FE_*` macros directly.

## Headers and C++

Start each header with the Apache-2.0 WITH LLVM-exception SPDX block followed by `#pragma once`.
Include other CCMath headers first, using quoted paths relative to the current header.
Then include standard headers in angle brackets. Don't include the standard cmath header in library headers.

Guard newer language features so the headers still compile as C++17.
Use [[nodiscard]] on internal helpers and accessors. Leave it off the public API.

Use named casts for conversions. If you need to copy a bit pattern, use bit_cast.
We prefer scoped enums, type aliases declared with using, brace initialization, and the `*_v` and `*_t` forms of type traits.

## Naming and macros

Use snake_case for functions, PascalCase for types, and snake_case_t for aliases.
For templates, use T for the primary type parameter and descriptive names such as Integer for the others.

Use `CCMATH_*` for public macros, version numbers, and compiler configuration.
Use `CCM_*` for internal macros, including the `CCM_CONFIG_*` build flags.

## Comments

When documenting a public function, use Doxygen's `\brief`, `\param`, `\tparam`, and `\return` commands as needed.
If a kernel needs a workaround, leave a short comment explaining which inputs or compiler behavior require it.

## Build and lint

If you add a build option, set its default in the [headers](include/ccmath).
Then add it to [library.json](packaging/library.json) and [regenerate the build files](CONTRIBUTING.md#library-build-files).

If a build command fails, make sure the error message tells the user which file or setting to check.

Use <code>python3 tests/independence/check.py --source-only</code> to audit headers and examples with
[Tree-sitter](.github/ci/requirements-cpp.txt). The compile and link checks run separately.

Before pushing, [build with warnings treated as errors](CONTRIBUTING.md#build-from-the-command-line) and run the same checks we run in CI.

```sh
bash tools/ensure_format.sh
bash tools/run_clang_tidy.sh
```

The [clang-tidy script](tools/run_clang_tidy.sh) uses the ninja-clang-debug preset by default.
To check another build, pass the path to its `compile_commands.json` file.
