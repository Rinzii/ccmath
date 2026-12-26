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

> [!NOTE]
> If you aren't using AI for your contribution, you can skip to [Opening a pull request](#opening-a-pull-request).

If you need to use AI, please follow these guidelines.
We're not trying to make a broader statement about AI. Instead we want to respect the time our maintainers spend reviewing contributions and protect the people who rely on CCMath.

AI can make mistakes. If we miss one, someone can use a function exactly as intended and still get the wrong result.
We owe it to our users to make sure our work is of high quality.
They should be able to trust that humans have rigorously engineered and reviewed the code they rely on for accurate results.
That's why we hold AI-assisted contributions to a vastly higher standard.

Additionally, we don't accept fully autonomous pull requests. The only exception is automation we've approved for routine tasks such as dependency updates from Dependabot.

### What counts as AI assistance?

This policy covers any use of generative AI in your contribution, including accepting AI-generated inline completions in your editor.
Ordinary IDE autocomplete, static analysis, formatting, and spellchecking don't count unless you use a generative AI feature.

We consider AI use significant if it materially affects your research, design, implementation, tests, proofs, or documentation.
For example, if an AI suggestion changes which algorithm you choose, you need to [disclose it](#disclosure-and-attribution) even if you write every line yourself.

### Working on an issue

For students and engineers who are still learning, a more approachable issue can be a good place to start.
Working through one gives them a chance to see how we choose an algorithm, implement a math function, and check its accuracy.
That experience can also open the door to more difficult tasks.

We don't want to take that opportunity away from them! That's why we allow AI only for translation on easy tasks, including those labeled **D4: Low** or **D5: Trivial**.
The same applies to any issue labeled **good first issue**, regardless of difficulty.

On tasks we don't restrict, AI can help you compare approaches, but you still have to make the engineering decisions yourself and be able to explain your reasoning.
Whatever the task, you must take an active part in the work from design through review.
Simply coordinating AI tools, approving their output, or relaying feedback isn't enough.

Additionally, you must write your own [code comments](CONVENTIONS.md#comments), including Doxygen comments.
If you need to use AI, you may only use it to translate a comment you've already written in full.

We're happy to [discuss your approach](#accuracy-and-rounding-goals), but we won't make engineering decisions for an AI tool.
Your questions must be your own, even if you need AI to translate them. Don't pass along questions an AI tool generated for you.

Before you ask, take the time to understand the problem and try to work out a solution yourself.
Ideally, tell us how you'd approach it, why you think that would work, and which assumption you'd like us to confirm.
If you're stuck, let us know what you've considered and where you're unsure.

### Before you submit your changes

Review every change yourself even if you've already read an AI-generated summary.
You must understand the work well enough to explain and justify it without assistance.

Along with [testing your changes](#testing-math-changes), independently verify your claims about correctness, benchmark results, compiler behavior, and mathematical proofs.
Also check that each source you cite exists and supports your claim. You're responsible for any fabricated results or citations.

Include all applicable proofs in the same pull request.
If we relax or waive a proof requirement for work done without AI, that exception doesn't carry over to AI-assisted work.

Choose the tools that fit what you're proving. For each proof, tell us what it establishes and how we can rerun it.
For example, our [lgamma check](tests/proofs/math/check_lgamma.py) reads the polynomial coefficients from the double implementation.
It then uses [Sollya](tests/proofs/math/lgamma_double.sollya) to bound the approximation error on the interval $\lbrack 2.375, 3.375 \rbrack$.

### Disclosure and attribution

List only humans as commit authors or co-authors.
If AI helped write a change, please still include "coauthored" in the commit message. Don't name the tool or add a Co-authored-by trailer for it.

If you only used AI for [permitted translation or proofreading](#responding-to-reviewers), the same proof requirements apply as if you hadn't used AI.
You also don't need to include "coauthored" in the commit message.

Apart from [translated pull request comments](#responding-to-reviewers), please describe each significant use of AI only in the pull request description.
Even if you disclose how you used AI, the limits on its use and all other contribution requirements still apply.

### Responding to reviewers

When we ask about a change, please explain your reasoning in your own words.
Don't have AI respond on your behalf or copy its answers into the discussion.

The same [limits on AI use](#working-on-an-issue) apply during review.
On easy tasks and issues labeled **good first issue**, we allow AI only for translation. On other tasks, we also allow it for spelling and grammar.
If you use AI to translate all or part of a pull request comment, please say so in that comment.

If you can't explain your changes or you leave the review discussion to AI, we may close your pull request.
We'll base that decision on how you explain your work and respond to feedback.
We won't close a pull request based solely on your writing style, how quickly you reply, or a suspicion that you used AI.

We're not on a witch hunt. We think AI can help people do good work, but we also believe it needs to be used responsibly.
It's no substitute for human engineering.

## Opening a pull request

Before pushing, rerun the [build and tests](#build-from-the-command-line).
Also run the [formatting and lint checks](CONVENTIONS.md#build-and-lint). Use the [pinned version of clang-format](tools/clang_format_version) for the formatting check.

Please keep each pull request focused on one change. Open it against main unless the fix only applies to a release branch. Use a short, imperative title without a trailing period.

In the [pull request template](.github/PULL_REQUEST_TEMPLATE.md), tell us what you changed and how you tested it.
Also link any related issues. For numerical changes, include the commands we can use to reproduce your results.

Cite any algorithms or reference implementations you used. If you adapted code from another project, also cite the source alongside the code.
By contributing, you confirm that you can license your changes on terms compatible with [CCMath's license](LICENSE).

Whether or not you used AI, you're responsible for addressing review feedback and fixing any defects or regressions your changes introduce.
Please reply to each review comment. If you disagree with a suggestion, we'd like to hear how you'd approach it.

Once you've pushed your changes, please click "Resolve conversation" on GitHub for each review thread you've addressed.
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

> [!NOTE]
> If you aren't using AI for your contribution, you can skip to [Opening a pull request](#opening-a-pull-request).

If you need to use AI, please follow these guidelines.
We're not trying to make a broader statement about AI. Instead we want to respect the time our maintainers spend reviewing contributions and protect the people who rely on CCMath.

AI can make mistakes. If we miss one, someone can use a function exactly as intended and still get the wrong result.
We owe it to our users to make sure our work is of high quality.
They should be able to trust that humans have rigorously engineered and reviewed the code they rely on for accurate results.
That's why we hold AI-assisted contributions to a vastly higher standard.

Additionally, we don't accept fully autonomous pull requests. The only exception is automation we've approved for routine tasks such as dependency updates from Dependabot.

### What counts as AI assistance?

This policy covers any use of generative AI in your contribution, including accepting AI-generated inline completions in your editor.
Ordinary IDE autocomplete, static analysis, formatting, and spellchecking don't count unless you use a generative AI feature.

We consider AI use significant if it materially affects your research, design, implementation, tests, proofs, or documentation.
For example, if an AI suggestion changes which algorithm you choose, you need to [disclose it](#disclosure-and-attribution) even if you write every line yourself.

### Working on an issue

For students and engineers who are still learning, a more approachable issue can be a good place to start.
Working through one gives them a chance to see how we choose an algorithm, implement a math function, and check its accuracy.
That experience can also open the door to more difficult tasks.

We don't want to take that opportunity away from them! That's why we allow AI only for translation on easy tasks, including those labeled **D4: Low** or **D5: Trivial**.
The same applies to any issue labeled **good first issue**, regardless of difficulty.

On tasks we don't restrict, AI can help you compare approaches, but you still have to make the engineering decisions yourself and be able to explain your reasoning.
Whatever the task, you must take an active part in the work from design through review.
Simply coordinating AI tools, approving their output, or relaying feedback isn't enough.

Additionally, you must write your own [code comments](CONVENTIONS.md#comments), including Doxygen comments.
If you need to use AI, you may only use it to translate a comment you've already written in full.

We're happy to [discuss your approach](#accuracy-and-rounding-goals), but we won't make engineering decisions for an AI tool.
Your questions must be your own, even if you need AI to translate them. Don't pass along questions an AI tool generated for you.

Before you ask, take the time to understand the problem and try to work out a solution yourself.
Ideally, tell us how you'd approach it, why you think that would work, and which assumption you'd like us to confirm.
If you're stuck, let us know what you've considered and where you're unsure.

### Before you submit your changes

Review every change yourself even if you've already read an AI-generated summary.
You must understand the work well enough to explain and justify it without assistance.

Along with [testing your changes](#testing-math-changes), independently verify your claims about correctness, benchmark results, compiler behavior, and mathematical proofs.
Also check that each source you cite exists and supports your claim. You're responsible for any fabricated results or citations.

Include all applicable proofs in the same pull request.
If we relax or waive a proof requirement for work done without AI, that exception doesn't carry over to AI-assisted work.

Choose the tools that fit what you're proving. For each proof, tell us what it establishes and how we can rerun it.
For example, our [lgamma check](tests/proofs/math/check_lgamma.py) reads the polynomial coefficients from the double implementation.
It then uses [Sollya](tests/proofs/math/lgamma_double.sollya) to bound the approximation error on the interval [2.375, 3.375].

### Disclosure and attribution

List only humans as commit authors or co-authors.
If AI helped write a change, please still include "coauthored" in the commit message. Don't name the tool or add a Co-authored-by trailer for it.

If you only used AI for [permitted translation or proofreading](#responding-to-reviewers), the same proof requirements apply as if you hadn't used AI.
You also don't need to include "coauthored" in the commit message.

Apart from [translated pull request comments](#responding-to-reviewers), please describe each significant use of AI only in the pull request description.
Even if you disclose how you used AI, the limits on its use and all other contribution requirements still apply.

### Responding to reviewers

When we ask about a change, please explain your reasoning in your own words.
Don't have AI respond on your behalf or copy its answers into the discussion.

The same [limits on AI use](#working-on-an-issue) apply during review.
On easy tasks and issues labeled **good first issue**, we allow AI only for translation. On other tasks, we also allow it for spelling and grammar.
If you use AI to translate all or part of a pull request comment, please say so in that comment.

If you can't explain your changes or you leave the review discussion to AI, we may close your pull request.
We'll base that decision on how you explain your work and respond to feedback.
We won't close a pull request based solely on your writing style, how quickly you reply, or a suspicion that you used AI.

We're not on a witch hunt. We think AI can help people do good work, but we also believe it needs to be used responsibly.
It's no substitute for human engineering.

## Opening a pull request

Before pushing, rerun the [build and tests](#build-from-the-command-line).
Also run the [formatting and lint checks](CONVENTIONS.md#build-and-lint). Use the [pinned version of clang-format](tools/clang_format_version) for the formatting check.

Please keep each pull request focused on one change. Open it against main unless the fix only applies to a release branch. Use a short, imperative title without a trailing period.

In the [pull request template](.github/PULL_REQUEST_TEMPLATE.md), tell us what you changed and how you tested it.
Also link any related issues. For numerical changes, include the commands we can use to reproduce your results.

Cite any algorithms or reference implementations you used. If you adapted code from another project, also cite the source alongside the code.
By contributing, you confirm that you can license your changes on terms compatible with [CCMath's license](LICENSE).

Whether or not you used AI, you're responsible for addressing review feedback and fixing any defects or regressions your changes introduce.
Please reply to each review comment. If you disagree with a suggestion, we'd like to hear how you'd approach it.

Once you've pushed your changes, please click "Resolve conversation" on GitHub for each review thread you've addressed.
