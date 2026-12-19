# Contributing to CCMath

Thanks for taking the time to contribute to CCMath. If you're not quite sure where to start, take a look at our [open issues](https://github.com/Rinzii/ccmath/issues).

We ask that you follow our [code of conduct](CODE_OF_CONDUCT.md) and [project conventions](CONVENTIONS.md).

## Filing an issue

Please report security issues privately as outlined in our [security policy](SECURITY.md).

Please check our existing issues first. If someone's already opened one, feel free to add any details we might be missing.

For a new bug, [open a bug report](https://github.com/Rinzii/ccmath/issues/new?template=bug_report.yml) with a small example or the steps we can use to reproduce it.
Also let us know what you expected to happen and what happened instead.

If there's a feature you'd like to see added, [open a feature request](https://github.com/Rinzii/ccmath/issues/new?template=feature_request.yml) and tell us how you'd use it.
Please wait for a maintainer to approve the request before you start working on it.

For other changes, such as improving the tests or documentation, you can [open a task](https://github.com/Rinzii/ccmath/issues/new?template=task.yml).

## Sharing new research

If you're working on a new way to implement or test a math function, we'd like to hear about it!
Feel free to share your work in a related issue. Tell us a bit about your approach and how we can reproduce any results you have.

We're also interested in papers you've come across that might be useful to CCMath.
Include a link to the paper and let us know which part you think we should look at.

## Accuracy and rounding goals

Before adding a function or changing its accuracy, please discuss it with a maintainer.
Let's agree on the algorithm, error bound, and test cases up front.

Our goal is to round each result correctly in all four standard rounding modes, though your initial implementation can support fewer modes.
For approximations, we require a tested error bound of at most 4 ULP in each supported mode.

Document the supported modes and error bounds alongside the function. Also open an issue for any remaining work.

If you're new to implementing math functions, you might also find my guide [Approximating Functions (PDF)](docs/approximating_functions/APPROXIMATING_FUNCTIONS.pdf) helpful!
In it, I go over how to approximate a function with Sollya, implement it in C++, and check its accuracy.

## Making changes

Fork CCMath, clone your fork, and create a branch for your changes.

### Build from the command line

The [CMake preset](CMakePresets.json) below uses Clang and Ninja.
From the repository root, build the examples and unit tests with warnings treated as errors. Then run the tests.

```sh
cmake --preset ninja-clang-debug -DCCMATH_ENABLE_AGGRESSIVE_WARNINGS=ON -DCCMATH_ENABLE_WARNINGS_AS_ERRORS=ON
cmake --build --preset build-ninja-clang-debug
ctest --preset test-ninja-clang-debug --output-on-failure
```

If you're using another compiler, you can list the available configure, build, and test presets with the following command.

```sh
cmake --list-presets=all
```

You can also [build the tests separately](tests/README.md) or use an installed copy of GoogleTest.

### Library build files

If you change the [shared settings](packaging/library.json) or [templates](packaging/templates), regenerate the build files with [uv](https://docs.astral.sh/uv/).
Run these commands from the repository root and include the updated files in your pull request.

```sh
uv run --locked ccmath generate --all
uv run --locked ccmath check
```

### Adding files

Keep CCMath header-only and compatible with our [supported C++17 compilers](README.md#compiler-support).
For [standard math functions](https://wg21.link/c.math), match the names, overloads, and behavior of the C++ standard library.

When you add a function, follow the [layout and naming conventions](CONVENTIONS.md#project-layout) of the other functions in that family.
Also include the new header in the family header.

Put your tests alongside the others in [tests/src](tests/src) and end each file name with _test.cpp.
If you're adding a test family or your tests need special compiler settings, register them in [tests/unit/CMakeLists.txt](tests/unit/CMakeLists.txt).

## Testing math changes

Please include tests in the same pull request as your changes. If you're fixing a bug, start with a regression test that fails without your fix.

Test the public overloads at compile time and at runtime. Also test the kernel directly.
For each affected type, cover edge cases and error handling.

Check numerical changes against an independent reference in the [rigorous tests](tests/rigorous/README.md).
If you sampled the inputs, report the largest error you observed along with the input range, implementation, type, and rounding mode.

Update and rerun any affected [proofs](tests/proofs/README.md). For optimizations, [benchmark](benchmarks/README.md) both versions with the same inputs and compiler settings.

## AI usage

If you used AI in any significant capacity, please describe each use in the pull request description only.
This applies to research, proofs, tests, and documentation as well as code.

I hold AI-assisted contributions to a vastly higher standard. As the author, you must be able to explain and justify the AI's work without any assistance.

I also expect you to include Lean, Gappa, and Sollya proofs in the same pull request. For each proof, please tell us what it establishes and how we can rerun it.

I ask that you only list humans as commit authors or co-authors. If AI helped write a change, please still include "coauthored" in the commit message. Don't name the tool or add a Co-authored-by trailer for it.

## Opening a pull request

Before pushing, rerun the [build and tests](#build-from-the-command-line).
Also run the [formatting and lint checks](CONVENTIONS.md#build-and-lint). Use the [pinned version of clang-format](tools/clang_format_version) for the formatting check.

Please keep each pull request focused on one change. Open it against main unless the fix only applies to a release branch. Use a short, imperative title without a trailing period.

In the [pull request template](.github/PULL_REQUEST_TEMPLATE.md), tell us what you changed and how you tested it.
Also link any related issues. For numerical changes, include the commands we can use to reproduce your results.

Cite any algorithms or reference implementations you used. If you adapted code from another project, also cite the source alongside the code.
By contributing, you confirm that you can license your changes on terms compatible with [CCMath's license](LICENSE).

Please reply to each review comment. If you disagree with a suggestion, we'd like to hear how you'd approach it.

Once you've pushed your changes, please click "Resolve conversation" on GitHub for each review thread you've addressed.
