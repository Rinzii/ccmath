# Contributing to CCMath

Start with the [Road to v1.0.0 milestone](https://github.com/Rinzii/ccmath/milestone/1) for accuracy fixes and missing functions.
The [hyperbolic](https://github.com/Rinzii/ccmath/issues/6) and [special function](https://github.com/Rinzii/ccmath/issues/9)
trackers list work by function.

## Core tenets

1. Follow the requirements for [`<cmath>` in the C++ draft](https://wg21.link/c.math) and
   [`<math.h>` in the C draft](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3998.pdf#page=268). Check special
   values and how domain, pole, and range errors affect `errno` and floating-point exceptions.
2. Keep CCMath header-only and usable in C++17. Check `constexpr` overloads with `static_assert` and at runtime.
3. Start with a portable scalar kernel. A builtin or system math function must meet the same requirements for every
   type and rounding mode that uses it.
4. Match the target implementation where the standard leaves the result unspecified or implementation-defined.
5. Include public API tests for required edge cases and ULP bounds with each numerical change.
6. Match the `<cmath>` names and overloads. Follow the library's [dispatch](CONVENTIONS.md#dispatch) and
   [Doxygen conventions](CONVENTIONS.md#comments).

## Project layout

Keep overloads and argument promotion in the [public header](include/ccmath/math). Put its kernel in the adjacent
`__<function>/kernel.hpp`. A predicate can call its kernel directly. If a function needs to choose a runtime
implementation, keep that decision in [`policy.hpp`](include/ccmath/math/expo/__exp/policy.hpp).

Include new functions from their family header. Use paths relative to the header that includes them.
[Shared code](CONVENTIONS.md#project-layout) goes in `__internal/` and non-standard extension functions go in
[`ccm::ext`](include/ccmath/ext). Keep `<cmath>` out of library headers. Preserve public overloads and include paths
when moving code. Keep numerical fixes separate from the move.

## Adding files

| Change              | Where it goes                                                                                                              |
|---------------------|----------------------------------------------------------------------------------------------------------------------------|
| Public function     | Add a header under [math](include/ccmath/math/) and include it from the family header.                                     |
| Unit test           | Add a file ending in _test.cpp to a [test family](tests/src/). See [tests](tests/README.md) for special compiler settings. |
| Example             | Put a .cpp file in [examples/src](examples/src/).                                                                          |
| Function benchmark  | Put a .bench.cpp file in the matching [benchmark family](benchmarks/src/math/).                                            |
| Fuzz driver         | Put a file ending in _fuzz.cpp in [fuzzing/src/math](fuzzing/src/math/).                                                   |
| Shared build option | Add an entry to [library.json](packaging/library.json) and [regenerate](#library-build-files).                             |

New headers need no build steps. The next build picks up new tests, examples, benchmarks, and fuzz drivers in enabled families.

## Accuracy and rounding goals

Our goal in all four IEEE rounding modes is the exact result rounded once to the destination type.
A function can ship with a tested error bound of at most 4 ULP while work on correct rounding continues. It can
also ship with fewer modes, for example `FE_TONEAREST` alone. Document the bound and modes at the function.
Track what remains in a `TODO` and an issue.

Implement `double` at its own precision. If a `long double` overload delegates to `double`, document the loss of
precision on targets with a wider `long double`. For a new approximation, see the [Sollya guide](docs/approximating_functions/APPROXIMATING_FUNCTIONS.pdf).

Once the accuracy requirements are met, aim for performance comparable to the platform `libm`. For optimizations,
[benchmark](benchmarks/README.md) both revisions in a release build with the same inputs and compiler settings.

When coverage changes, update the [function status](docs/STATUS.md) and [supported rounding modes](docs/ROUNDING_STATUS.md).
The [ULP tables](docs/ULP_STATUS.md) record measured errors by function and type.

## Library build files

Use [library.json](packaging/library.json) for shared options and [version.hpp](include/ccmath/version.hpp) for the version.
Add a boolean option with a name and help text. For example, disable_errno maps to CCM_CONFIG_DISABLE_ERRNO.
Use the macro field for a different spelling and non_msvc_flag for a compiler flag.

The folders under [templates](packaging/templates/) and [examples](packaging/examples/) mirror the files for each build system.
[Registry templates](packaging/registries/) follow the same rule. Add a file where you want it to appear, with an extra .in suffix.
Use double square brackets for Jinja substitutions, such as [[ version ]]. CMake and package variables stay intact.

Run the [packaging commands](packaging/ccmath_packaging/cli.py) with [uv](https://docs.astral.sh/uv/) from the repository root.

```sh
uv run --locked ccmath generate --meson --msbuild
uv run --locked ccmath generate --all
uv run --locked ccmath check
```

Generation defaults to CMake. Combine --cmake, --msbuild, --bazel, --meson, and --premake to select systems.
Use --all after changing shared settings. Add --check to report stale files without writing them.
The check command runs Ruff, ty, the generated file check for every build system, and the packaging tests.

CMake also refreshes the [standalone test options](tests/cmake/LibraryOptions.cmake).
Use --output-dir to export just the library build files or --examples to [generate individual projects](examples/README.md).

Use release to build archives and registry entries in a new directory, then verify to test the archives.
The version defaults to version.hpp. To override it, pass a version before the directory name.
Use prepare to recreate just the registry entries from a tarball.

```sh
uv run --locked ccmath release out/release
uv run --locked ccmath verify out/release
```

## Build from the command line

You only need a C++17 compiler to use [the headers](include/ccmath). The optional developer presets require CMake 3.25 or newer.
Without presets, CMake 3.18 supports the interface target and 3.20 supports tests and examples. This Clang and Ninja preset builds both.

```bash
cmake --preset=ninja-clang-debug \
  -DCCMATH_ENABLE_AGGRESSIVE_WARNINGS=ON \
  -DCCMATH_ENABLE_WARNINGS_AS_ERRORS=ON
cmake --build --preset=build-ninja-clang-debug
ctest --preset=test-ninja-clang-debug --output-on-failure
```

Use `cmake --list-presets=all` for other presets, including Visual Studio. Set `CMAKE_CXX_STANDARD` at configure
time to test another C++ standard. See [developer targets](cmake/config/DeveloperTargets.cmake) for individual options.

## Testing math changes

The [test project](tests/README.md) builds directly against the headers.

Test the kernel directly and the public overload separately. A public call can select a builtin even during constant evaluation.

Test each supported type at its boundaries, including signed zero, subnormals, overflow, underflow,
and hard-to-round inputs where applicable. Use the [floating-point environment fixture](tests/shared/utils/fenv_fixture.hpp)
for exception flags and rounding modes. Clear `errno` before checking how a call affects it. For changes to error handling,
exercise the relevant `CCMATH_DISABLE_ERRNO` or `CCMATH_DISABLE_FENV` build as well.

Unit tests can compare against the platform `libm`. Check numerical changes against an independent reference in
the [rigorous suite](tests/rigorous). Use [MPFR](tests/shared/oracle) for exceptional inputs and `long double`.
For regular finite inputs, use CORE-MATH in all four modes where a reference exists. When a search finds a wrong
result, save the inputs and expected bits in a unit test.

For a sampled run, report the largest observed ULP error with the input range, type, implementation, and rounding mode.
If you change coefficients or evaluation order covered by a [proof](tests/proofs/README.md), rerun it and update the note.
State which expression it certifies and which rounding and FMA assumptions it uses.

## Filing an issue

In a [bug report](https://github.com/Rinzii/ccmath/issues/new?template=bug_report.yml),
give the input, expected result, and actual result. Use hexadecimal floating-point literals for finite values and identify your reference.
Follow the [security policy](SECURITY.md) for vulnerability reports.

Get maintainer approval in an [issue](https://github.com/Rinzii/ccmath/issues) before implementing a new feature.
Agree on the types, rounding modes, and error bound for a new function. For changes to accuracy or range reduction,
discuss the algorithm and test inputs first. A draft PR can start with those tests. Get sign-off on the approach before requesting review.

## Opening a pull request

Work on a topic branch in your fork. PRs from a fork's `main`, `master`, or `develop` close automatically. Target
`main` unless the fix applies only to a release branch. Maintainers handle backports. Never force-push `main`.

Use a one-line imperative title without a trailing period. Read the diff outside your editor and run the build and
tests above. In the [PR template](.github/PULL_REQUEST_TEMPLATE.md), explain the change and list the
presets, compilers, and platforms you tested.

For numerical changes, cite the algorithm or derivation and give the command to reproduce your comparison or proof.
State which types and rounding modes it covers. Link the tracking issue for any accuracy limits.

If you adapt code, cite its source beside the code and in the PR. By contributing, you confirm that you can license
the change on terms compatible with [`Apache-2.0 WITH LLVM-exception`](LICENSE).

Reply to each review comment. If the code was easy to misread, clarify it for the next reader.

## Releases and tags

Maintainers stabilize each minor series on a release branch such as `release/0.3.x`. Use annotated tags named
`vMAJOR.MINOR.PATCH` for releases and `vMAJOR.MINOR.PATCH-rc.N` for candidates. Before `1.0`, a minor release may
include breaking API changes.
