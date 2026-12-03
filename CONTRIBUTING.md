# Contributing to CCMath

[Approximating Functions: A Practical Guide to Sollya and Function Implementation](docs/approximating_functions/APPROXIMATING_FUNCTIONS.pdf)
covers implementing elementary functions in CCMath.

Use [Issues](https://github.com/Rinzii/ccmath/issues) for bug reports and design reviews.

By contributing you confirm the change is yours to license and compatible with
Apache-2.0 WITH LLVM-exception.

## Project layout

- Put function-specific code beside its [public math header](include/ccmath/math), shared implementation in [__internal](include/ccmath/__internal),
  and experimental public helpers in [ext](include/ccmath/ext). See the [pow example](CONVENTIONS.md#project-layout).
- Add ordinary unit tests under [tests/src](tests/src). The [unit build](tests/unit) groups them by module.
  The [rigorous suite](tests/rigorous) runs the oracle campaigns using [shared harnesses](tests/shared/oracle).

## Core tenets

1. Always follow the C and C++ standard requirements for `<cmath>`. Match the specified semantics, domain and range handling, special values and error reporting
   (errno and the floating-point exception flags).
2. Prefer constexpr evaluation where the standard allows it. Check it with static_assert.
3. Prefer portable generic kernels over platform forks when both satisfy the standard.
4. Mirror supported compilers where the standard leaves behavior unspecified.
5. Test standards-mandated edge cases and ULP bounds on the public API in the same change.
6. Match the [standard math functions](https://en.cppreference.com/w/cpp/header/cmath) when naming and organizing public headers.
   Follow the [dispatch](CONVENTIONS.md#dispatch) and [Doxygen conventions](CONVENTIONS.md#comments).

## Accuracy and rounding goals

The goal for every function is correct rounding in all four IEEE rounding modes (FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO).
The result should match the infinitely precise value rounded to the destination type in the selected mode, bit for bit.

A function may ship before it meets that goal under the following conditions.

- A function that is not yet correctly rounded may ship with a stated, tested error bound of no more than 4 ULP.
  The [unit tests](tests/src/math) compare against the platform libm using [shared ULP helpers](tests/shared/utils).
  The [MPFR campaigns](tests/shared/oracle) compare against a high-precision reference rounded to the target type.
- A function may support fewer than the four rounding modes. Shipping
  `FE_TONEAREST` first, with the directed modes to follow, is fine.

At the function, document the current ULP bound and supported rounding modes. Describe the remaining work in a TODO and a tracking issue.
An undocumented compromise is a bug.

Accuracy and standards conformance come first. Once a function is correct, aim for performance comparable to the platform libm
where it implements the function. Before trading away speed, try keeping the common case quick with a fallback for inputs that need it.

## Build from the command line

From your checkout, list the available configure, build, and test presets with cmake --list-presets=all.
The [project](CMakeLists.txt) requires CMake 3.18 or newer. The [preset file](CMakePresets.json) requires CMake 3.25 or newer.
For a debug build with Ninja and Clang, use the following presets.

```bash
cmake --preset=ninja-clang-debug
cmake --build --preset=build-ninja-clang-debug
ctest --preset=test-ninja-clang-debug --output-on-failure
```

On Windows, choose the presets for your Visual Studio installation. Set CMAKE_CXX_STANDARD at configure time to test a specific standard.

## First PR

Fork the repository, clone your fork, and create a topic branch from main. Follow the conventions of the math family you change.
Do not include &lt;cmath&gt; under include/ccmath/. Build and test before [requesting review](#opening-a-pull-request).

## Issue and pull request workflow

### Branches

`main` is the development trunk and the target for almost all PRs. `release/N.x`
branches carry stabilization for a given minor series. Open fixes against `main`
first. A maintainer backports to a release branch when it applies. Never
force-push `main`.

### Releases and tags

Releases are annotated tags `vMAJOR.MINOR.PATCH`, with release candidates as
`vMAJOR.MINOR.PATCH-rc.N`. Below `1.0`, a minor bump may carry breaking API changes.

### Filing an issue

Use the [bug report form](.github/ISSUE_TEMPLATE/bug_report.yml). For numeric defects, give exact inputs and results
as hexadecimal floating-point literals and identify the source of the expected result.

### Agree on the approach first

Get a design review on the issue before implementing difficult numerical changes. For correctly rounded functions or work on accuracy,
ULP bounds, rounding modes, or range reduction, describe your approach and the exact inputs you plan to test.
A draft PR with just the acceptance tests and validation plan lets a maintainer review the method before you write the kernel.
Wait for a maintainer to sign off before opening a non-draft PR. For a new feature, wait for approval before implementation.

### Opening a pull request

PRs target `main` unless the fix is specific to a release branch. Keep the change
minimal and aligned with the function family you touch. Use a one-line imperative
subject with no trailing period. Open the PR from a topic branch, since a PR from your fork's `main`, `master` or `develop` is closed automatically.

Before requesting review, read the diff outside your editor, check that the warning-as-error build and test presets pass, and summarize
what changed and why. Separate unrelated work and refactors so reviewers can check each change more quickly and thoroughly.
Answer every review comment, even if only to confirm a fix. If a reviewer misreads the code, clarify the code or its comment
so the next reader has the explanation too.

### Cite your sources

In the issue or PR, name the algorithm and cite the paper, worked derivation, or reference implementation you studied.
Link the analysis or proof a reviewer can use to check the method, such as a Sollya script, a Gappa proof, or your MPFR comparison.

If you adapt code, cite its source in a comment on the adapted code as well as in the PR.
Only adapt code whose license is compatible with Apache-2.0 WITH LLVM-exception.

### Testing math changes

Include tests in the same change as the kernel.

- Exercise the implementation you changed. To test the generic power kernel, call
  [ccm::_internal::gen::pow_gen](include/ccmath/math/power/__pow/kernel.hpp) directly. A public call to
  ccm::pow can select a builtin even in constant evaluation. Test the public overload separately to cover dispatch.
- Validate numeric changes against MPFR, Sollya, or Gappa and identify the reference. Follow the MPFR harnesses under tests/shared/oracle.
  A comparison with the system libm alone is insufficient at a boundary.
- Test overflow, underflow, subnormals, signed zero, and the function's worst-case inputs.
- Cover every type the function is instantiated for, `float` and `double` at a
  minimum.
- For exception or errno behavior, use the fenv fixture at
  `tests/shared/utils/fenv_fixture.hpp`.

## More detail

- [CONVENTIONS.md](CONVENTIONS.md) for the code-level conventions
- [docs/STATUS.md](docs/STATUS.md) for module completion
- [Rounding status](docs/ROUNDING_STATUS.md) for runtime mode coverage and [ULP status](docs/ULP_STATUS.md) for measured errors
- [SECURITY.md](SECURITY.md) for vulnerability reports
