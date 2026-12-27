# Benchmarks

[Full report (PDF)](reports/ccmath-benchmarks.pdf) | [Benchmark explorer](https://ccmath.readthedocs.io/en/latest/benchmarks.html) | [All timings (ZIP)](reports/observations.zip) | [Workflow runs](https://github.com/Rinzii/ccmath/actions/workflows/bencher.yml)

The [previous reports](https://github.com/Rinzii/ccmath/tree/426d80ae65a67e6b65a7a5c4b83f8bbd35f5609b/benchmarks/reports) used the generic kernel as the baseline.

## What we measure

Each build uses the same ordered input bytes for a given function, type and workload.
We compile the [default public API](../include/ccmath), generic kernels, [deterministic mode](../docs/DETERMINISTIC.rst) and C++ standard library calls in separate executables.
The generic build calls the internal math kernels and disables comparison builtins. For inline operations with one implementation, such as integer absolute value, all three modes use that implementation.
The default API and the standard library use direct calls in the same loop with the same optimization flags. The compiler can inline, vectorize or emit a library call for either one.
The default executable also measures third-party libraries. For C libraries loaded by symbol, the exact same loop calls either a library function or the default CCMath function through a pointer. We measure both paths and subtract no overhead.
The C++ calls section lists the standard library header version, input types and source expressions. For example, the standard library counterpart to ccm::gamma is std::tgamma.
The compiler may emit instructions, calls or both. We list linked targets and selected math instructions separately for batch and latency. Static call sites include fallbacks that may never run.
The evidence archive contains generated kernels, compile_commands.json, a list of linked libraries, disassembly and per-kernel instruction locations.

| Measurement | How to read it |
|---|---|
| Throughput | Each output uses independent inputs. More results per second is faster. Automatic vectorization is allowed. |
| Reciprocal throughput | Elapsed batch time divided by the number of results. Fewer nanoseconds per result is faster. |
| Scalar latency | Each result selects the address of the next input. The reported time includes that dependency and load. |
| Speed change | Direct calls use the default API baseline. Native library calls use the pointer baseline. +25% means 1.25× as fast. −50% means half as fast. |
| Application throughput | One result means a complete rotation, distance, harmonic sum, drag step or log-sum-exp evaluation. Squared distance is an arithmetic control. |
| SIMD packs | The compiler probe selects the native float and double widths. We time absolute value, squared distance and fused multiply-add where the pack supports fusion. Times are per result. |
| Runtime SIMD off | A separate public API build defines CCM_CONFIG_DISABLE_RUNTIME_SIMD. Compare its batch and chain times to default to isolate the effect of the switch. Both builds allow compiler vectorization. |

The [dependency chain](src/standard/registry.py) combines a byte of each result with an opaque zero mask.
This keeps the next address dependent on the previous calculation while preserving the original inputs, even when the implementations round differently.
We report an identity chain for each precision to show the cost of the loop and dependent load. We leave that cost in the measurement.
We compare output hashes across latency and throughput for every input profile measured both ways.
If the outputs differ, we repeat both loops and check each against the numerical reference. The report lists how many inputs differed. The archive keeps both sets of values. Unstable results or differences without a reference stop the run.

The [input catalog](src/standard/families) covers float, double, native long double and selected integer and mixed overloads.
The report lists the significand width because long double can have the same precision as double.
We omit signatures whose input types alone determine the result.

### Input sets

We time common inputs and a [second draw](src/standard/prepare_corpus.py) from the same domains with a different seed for each primary floating-point signature.
Both sets contain 4,096 tuples. Repeating a timing block measures variation on that fixed input set.
The second draw checks whether a difference persists on fresh inputs. The report counts comparisons that agree, reverse direction or remain inconclusive. These are descriptive counts across many comparisons.

| Input set | What it tests |
|---|---|
| [Difficult](src/standard/hard_inputs.py) | Large angles, subnormals, cancellation, range reduction and overflow thresholds in the target precision |
| [Exponent range](src/standard/suite_inputs.py) | Random significands with exponents spaced from the smallest to the largest normal binade |
| Boundaries | Neighbors of integer or half-integer quotients, rounding thresholds, axes, negative integer poles and scaling limits |
| Floating-point classes | Half normal values and equal shares of signed zeros, subnormals, infinities and quiet NaNs in the tested operand |
| [Grouped and shuffled](src/standard/suite_kernels.py) | The same double tuples in three groups of 50%, 25% and 25%, then in random order |
| Repeated | One tuple fills the batch, exposing predictable paths |
| Edge-heavy and rare | About 90% adversarial inputs or 2% alternate inputs, timed separately |
| Correlated applications | Synthetic sequences of 64 samples, with rotating points, near and distant pairs, harmonic phases, fixed time steps and varying logit gaps |

The application sequences do not estimate production frequencies. Distance and squared distance use the same coordinates in both application profiles.
The [input audit](campaign/corpus_audit.py) checks the actual wire bytes before timing, including the exponent strata, floating-point classes, distinct tuples, and grouped versus shuffled order.
The archive records the seed, ordered SHA-256 and sorted tuple SHA-256 for each timed set. Distinct counts include the full tuple and distinguish both signs of zero.
We sample accuracy on eligible common, second-draw, difficult, exponent-range and boundary workloads.

## Measurement protocol

[Google Benchmark](https://github.com/google/benchmark/blob/main/docs/user_guide.md) times preloaded batches using wall time.
Input generation, file reads, library resolution and accuracy checks occur outside the timed loop.
The [harness](shared/batch.hpp) keeps output stores observable.

The default run uses 12 paired blocks and a 3 ms warmup. Each case runs for at least 10 ms per block on Linux and macOS or 32 ms on Windows to accommodate the coarser CPU timer.
The [runner](campaign/suite.py) randomizes workload order and rotates the executables and libraries. A complete rotation visits every position once.
We repeat the entire paired block in the same order if a sample records zero CPU time. We also repeat it when wall time exceeds twice the CPU time and the difference between wall and CPU time exceeds one second.
The archive keeps the rejected blocks. The report verifies each rejection and uses only complete blocks. Three interrupted attempts stop the run.
The build page counts samples where wall time exceeded thread CPU time by over 10% and reports the largest gap. Both scheduling and a coarse CPU timer can contribute.
We report the median and central 95% interval from 10,000 bootstrap draws. Each draw resamples whole blocks, keeping the default and comparison times paired.
Each block gives one speed ratio, matching baseline time divided by comparison time. We take the median on a logarithmic scale so swapping the two implementations inverts the ratio and interval. A ratio of 1.25 gives a speed change of +25%.
Dividing the displayed median times can give a different answer. Green and orange mark intervals entirely above or below 0% at the displayed precision.

The [accuracy pass](campaign/report_accuracy.py) checks eligible floating outputs against target-format references or matching directed MPFR bounds at round-to-nearest, ties-to-even.
We count representable steps between finite results. We show the worst channel's 99th percentile and maximum error, plus separate counts for non-finite class and signed-zero differences.
The raw report retains each channel. Some operations permit either zero sign. The results only describe the measured inputs.

The [compilation probes](campaign/compile_bench.py) measure build time, peak resident memory and object size. Each probe compiles 64 inputs in one warmup build and seven measured builds by default.

Linux selects an allowed CPU or accepts an explicit CPU number. Where supported, hardware counters report cycles, instructions and branch misses per result.
Use these diagnostics within one machine. For release measurements, reserve a core and its SMT sibling, control frequency and temperature, and avoid competing jobs.
See [Reducing variance](https://github.com/google/benchmark/blob/main/docs/reducing_variance.md) and the [LLVM libc math benchmarks](https://libc.llvm.org/math/).
Hosted runners can vary between runs. The manifest records the observed controls and leaves unknown conditions unverified.

## Boundary fix timings

We timed the public functions and the generic two-argument hypot kernel before and after the boundary fixes in one Compiler Explorer process.
These are median CPU nanoseconds per call across nine batches of 50,000 calls after warmup on Linux x86-64 with glibc 2.39 and Clang 18.1.0rc. The C++17 build used optimization level 2 with dynamic rounding enabled.
Each batch cycled through i from 0 to 255 with d = i / 1024 and rounding to nearest.

| Function | Inputs | Before | After |
|---|---|---:|---:|
| pow, x87 long double | 1.125 + d, 1.75 | 268.46 | 270.90 |
| remainder, double | 2.25 + d, 0.875 | 8.04 | 8.50 |
| Generic hypot, double | 2.25 + d, 0.875 | 2.80 | 3.40 |

### Lgamma

The first accuracy fix increased the cost of generic double lgamma near 2.5 from 31.68 to 446.31 ns on macOS ARM64.
It evaluated the gamma polynomial twice, including a full compensated pass. The new implementation evaluates log Γ directly on [2.375, 3.375].

We compiled both versions into one executable and timed them on identical inputs. Each entry is the median of three runs in CPU nanoseconds per call.
Each run took the median of nine batches after warmup, alternating call order in round-to-nearest mode.
The ARM64 build used Apple Clang 21 and C++17 at optimization level 3 with floating-point contraction disabled. The x86-64 runs used the Compiler Explorer configuration above.

| Path | Inputs | ARM64 before | ARM64 after | x86-64 before | x86-64 after |
|---|---|---:|---:|---:|---:|
| Generic double | x | 451.61 | 9.95 | 615.27 | 25.12 |
| Public double | x | 7.87 | 7.89 | 23.03 | 22.78 |
| Generic double | x + 0.5 | 36.54 | 10.31 | 96.41 | 25.36 |
| Generic double | x + 2 | 37.02 | 31.33 | 108.12 | 75.55 |
| Generic double | −x − 0.375 | 236.66 | 55.11 | 376.40 | 139.34 |
| Generic double | −x / 16 − 2.71875 | 44.98 | 45.56 | 141.79 | 127.14 |
| Public float | −3.125 − d | 46.84 | 12.02 | 171.68 | 51.14 |
| Public float | 3.125 + d | 7.92 | 7.92 | 27.86 | 28.14 |

For double, x cycles through the midpoints of 1,024 equal subintervals of [2.375, 2.625].
Each batch used 65,536 calls for positive doubles, 32,768 for negative doubles and 50,000 for floats with d as above.
Across the 27 paired batches, the median speedup for generic double at x was 44.37× on ARM64 and 24.05× on x86-64.
The 95% bootstrap intervals for the median ratios were [43.82, 45.92] and [21.21, 24.34], respectively.

These short runs on a shared host don't establish a performance bound. The full benchmark reports above use separate workloads.

## Reports and history

The [weekly and manual workflow](../.github/workflows/bencher.yml) runs on standard GitHub-hosted runners.
It covers Linux x64 and ARM64 with GCC and Clang, macOS ARM64 with Apple Clang, and Windows x64 and ARM64 with MSVC.
Under **Run workflow**, choose **windows-msvc** for both Windows builds or **windows-x64-msvc** or **windows-arm64-msvc** for one. Weekly runs use **all**.

The workflow builds once per target and queues 80 measurement jobs. GitHub fills available slots up to 40 concurrent jobs by default. The repository variable CCMATH_BENCHMARK_RUNNERS sets the cap.
All implementations, input sets and repetitions of a function run on one machine. Each worker checks its executable, libraries and corpus against the original build before timing. Compilation probes run after timing.
If a job fails, choose **Re-run all jobs**. The report requires every build and measurement to come from the same workflow attempt.

Linux and Windows pin the benchmark to an allowed logical CPU. On Linux the choice accounts for activity on its visible SMT siblings. macOS reports average load across processors.
Workers wait up to two minutes for average load to fall to 5% or less. They sample every half second over a 1.5-second window on pinned CPUs or a five-second window on macOS. The PDF flags busier starts.
Linux requests the performance governor where exposed, Windows requests the high performance plan, and all three platforms request elevated scheduling priority.
The runner table and explorer show which settings took effect. Hosted machines cannot guarantee a reserved physical core, fixed clock speed or stable temperature.

| Comparison | Builds | Measured implementation |
|---|---|---|
| GNU libm | Linux | The host glibc libm.so.6 |
| LLVM libm | Linux | Math symbols from the LLVM libc archive, linked under separate names |
| musl | Linux | Math and floating-point environment objects built for the target architecture |
| Arm Optimized Routines | ARM64 Linux and macOS | The scalar entry points supplied by Arm |
| CORE-MATH | Linux and macOS | Binary32 and binary64 routines, plus available binary80 routines on x87 |
| OpenLibm | Linux and macOS | Shared library built from source |
| AMD LibM | Linux x64 | AOCL-LibM on AVX2 and FMA hosts |
| Intel LibM | Linux x64 | Intel compiler runtime when installed |

The [build definitions](cmake/BenchmarkLibms.cmake) pin external sources and packages. The report lists measured versions, symbol counts and binary hash prefixes.
Library coverage varies by function and precision. A dash means no measurement. A standard C++ expression may compile to the same library call as a direct comparison.
On binary128 hosts, some routines in [musl 1.2.5](https://distfiles.alpinelinux.org/distfiles/v3.21/musl-1.2.5.tar.gz) narrow inputs to double, including log2l in src/math/log2l.c. Check the accuracy columns before comparing their times.

Select **Download all benchmarks** in the workflow summary. Extract the archive and open explorer.html to compare implementations offline. The PDF covers every build in that run.
The same download includes observations.zip, the summary, chart, history and evidence.tar.gz. The evidence contains the raw Google Benchmark blocks, schedule, registrations, corpus hashes, source revision, build records, assembly and numerical results.
The report job recomputes medians and intervals from the raw observations. It checks times exactly. For log and exp rounding across platforms, the speed ratios may differ by up to 32 times binary64 machine epsilon in relative terms. The report uses the recomputed ratios.
Temporary build and measurement artifacts expire after one day. The complete download stays available for 90 days.
History compares runs with matching host, compiler, runtime, flags, settings and corpus.

The explorer lets you change the reference within a call path, filter comparisons by accuracy or speed change, and inspect the execution order and times in each block.
Export CSV saves the displayed implementations for one input set. Copy link preserves the selection.
The ZIP contains the measurements for all signatures, grouped by build and function family. Each build includes the original bootstrap draws so the browser can recompute paired intervals for any reference.

## Regression checks

[Changed-function timings](../.github/workflows/pr-benchmarks.yml) compare the PR base with the proposed merge on one Linux runner using the same CPU selection and power settings as the full suite. Pushes to main compare with the previous revision.
Each pass uses a 3 ms warmup and 10 ms minimum. We run both orders in every block, reverse the function order on the return pass, then compare the two averages.
New workloads get three runs. Retired workloads are listed without a regression comparison.
An advisory requires a slowdown greater than 10% in every block. With independent paired signs, the one-sided bound is the number of comparisons divided by two to the power of the block count.
We use at least eight blocks and increase the count to keep this bound at or below 0.05. Shared-host noise can correlate blocks, so investigate a flag on controlled hardware.

The workflow stores both sets of observations. Only trusted pushes to main with a configured BENCHER_PROJECT and BENCHER_API_KEY send paired regression measurements to Bencher.
The paired-ratio threshold uses the value metric in [Bencher Metric Format version 1](https://bencher.dev/docs/explanation/thresholds/).
The threshold uses the smallest candidate-to-base ratio across blocks. Timing changes alone do not reject pull requests.
