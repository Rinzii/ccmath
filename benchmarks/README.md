# Benchmarks

We benchmark the functions in [ccmath/math](../include/ccmath/math/) against MPFR, AMD LibM, OpenLibm, Boost.Math, and GCEM on the same inputs.
The coverage report lists the function timed or the reason a comparison is unavailable for each [workload](src/standard/families/).

Pass --function ccm::sin to measure just that function’s overloads.
To measure CCMath alone, use --no-comparisons with the [timing dependencies](campaign/requirements-timing.txt), or configure CMake with

```sh
cmake -S . -B build -DCCMATH_BUILD_BENCHMARKS=ON -DCCM_BENCH_ALL=ON -DCCM_BENCHMARK_COMPARISONS=OFF
```

## Testing methodology

### Accuracy

We check timed inputs and separate edge cases against MPFR or a function-specific reference under round-to-nearest. We report maximum error in ULPs for finite results of matching class, and count class, signed-zero, and integer mismatches separately.

### Performance

Google Benchmark measures nanoseconds per scalar result. MPFR runs at the destination precision with inputs and scratch storage prepared before timing. Timing includes conversion back to the native type. The [pow workloads](src/math/power/pow/corpus.json) distinguish compile-time exponents from runtime integer and noninteger exponents.

Each block runs in a fresh process with randomized benchmark order. A pilot sets the confirmatory block count. We exclude warmups, report paired 95% bootstrap intervals for changes in mean time, and apply Holm’s correction to planned comparisons within each suite across compilers.

CodSpeed reports simulated CPU time. We measure AMD LibM natively on x86-64 Linux with glibc, AVX2, and FMA.
Native artifacts include PDF and PNG plots, timings, and build and host details.

### Pull requests

We time affected public functions against main on the same runner, using identical inputs for each overload.
The report shows median nanoseconds per result and the median percentage change across three paired runs. A positive change means the PR took longer.
