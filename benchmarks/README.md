# Benchmarks

The standard suite measures [ccmath/math](../include/ccmath/math/) against available peers on identical inputs.
The coverage report identifies each measured implementation and gives the reason for unavailable [workloads](src/standard/families/).
The float and double pow, sqrt, sin, and cos comparisons include explicit CCMath compiler builtin and generic paths.
The comparison suite can also measure AMD LibM, Intel DPC++ LibM, OpenLibm, musl, GNU libm, LLVM libc, and CORE-MATH when their entry points are available.
Set CCM_BENCH_INTEL_LIBM to the absolute path of a locally installed libimf.so to enable Intel DPC++ LibM for a local comparison build.
Set CCM_BENCHMARK_GCEM to ON in a local comparison build to include GCEM where supported.

Pass --function ccm::sin to measure just that function’s overloads.
To measure CCMath alone, use --no-comparisons with the [timing dependencies](campaign/requirements-timing.txt), or configure CMake with

```sh
cmake -S . -B build -DCCMATH_BUILD_BENCHMARKS=ON -DCCM_BENCH_ALL=ON -DCCM_BENCHMARK_COMPARISONS=OFF
```

## Bencher

Create a public project on [Bencher Free](https://bencher.dev/pricing/).
In the repository’s Actions settings, set the BENCHER_PROJECT variable to the project slug.
Set the BENCHER_API_KEY secret to a [project API key](https://bencher.dev/docs/api/projects/keys/).

In GitHub Actions, select Benchmarks, then Run workflow. Choose the branch and leave measurements set to bencher.
GitHub builds the binaries and uploads them with their inputs. Bencher runs one batch at a time on Intel v1 with a five-minute limit per job.
The job output records the CPU model, CPU count, memory, and kernel visible inside the benchmark guest.
Run the same suite on main and your branch to compare their results in Bencher.
Hosted comparisons for the standard and pow suites select workloads with a registered external peer.
The input_profile setting selects common inputs, hard inputs, or both in separate batches. The runtime_providers setting can run GCEM independently with a matching CCMath sample.

Bencher reports median elapsed time per Google Benchmark iteration and sample standard deviation from nine interleaved repetitions after warmup.
The latency threshold uses a one-sided t-test with an upper boundary of 0.99 and up to 30 historical samples. Throughput gives scalar results per second.
Select native for the GitHub-hosted study with per-result timings and plots, or both to collect both reports.

Select compile as the measurements input to run only the compiler benchmarks.
Set compile_measurements to runtime, constant-init, or both to add compiler timing to an execution run.
The compiler benchmarks measure elapsed time to compile runtime-input code or a required constant initializer
for the supported pow, sqrt, sin, and cos overloads.
Both modes compare CCMath and GCEM against a matching no-math control that compiles the same harness without a math-library header or call.
Each hosted compiler probe has one untimed compile followed by seven timed compiles in alternating order.

Run both locally with this command.

```sh
python3 benchmarks/campaign/compile_bench.py --compiler clang++ --output compile-results.json
```

## Testing methodology

### Accuracy

We check timed inputs and separate edge cases against MPFR or a function-specific reference under round-to-nearest. We report maximum error in ULPs for finite results of matching class, and count class, signed-zero, and integer mismatches separately.
The hosted comparison workflow also archives output values from the Linux build host for pairwise ULP comparisons on common and hard inputs.

### Performance

The native study divides Google Benchmark’s elapsed time per iteration by the number of scalar results in the batch.
The [pow workloads](src/math/power/pow/corpus.json) distinguish compile-time exponents from runtime integer and noninteger exponents.

Each block runs in a fresh process with randomized benchmark order. A pilot sets the confirmatory block count. We exclude warmups, report paired 95% bootstrap intervals for changes in mean time, and apply Holm’s correction to planned comparisons within each suite across compilers.

We measure AMD LibM natively on x86-64 Linux with glibc, AVX2, and FMA.
Native artifacts include PDF and PNG plots, timings, and build and host details.

### Pull requests

We time affected public functions against main on the same runner, using identical inputs for each overload.
The report shows median nanoseconds per result and the median percentage change across three paired runs. A positive change means the PR took longer.
