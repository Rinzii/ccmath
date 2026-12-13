# Benchmarks

[Bencher Intel v1 report](reports/clang-intel-v1/README.md#index) from [workflow run 48858433480](https://github.com/Rinzii/ccmath/actions/runs/48858433480). This run predates the paired workloads.

The standard suite measures [ccmath/math](../include/ccmath/math/) against available peers on identical inputs.
The coverage report identifies each measured implementation and gives the reason for unavailable [workloads](src/standard/families/).
We use CCMath generic as our worst-case baseline for 19 scalar operations.
It implements the full function in software, though individual operations can still use hardware instructions.
The comparison suite can also measure AMD LibM, Arm Optimized Routines, Intel DPC++ LibM, OpenLibm, musl, GNU libm, LLVM libc, and CORE-MATH when their entry points are available.
Set CCM_BENCH_INTEL_LIBM to the absolute path of a locally installed libimf.so to enable Intel DPC++ LibM for a local comparison build.
Set CCM_BENCHMARK_GCEM to ON in a local comparison build to include GCEM where supported.

For local measurements, pass --function ccm::sin to measure just that function’s overloads.
To measure CCMath alone, use --no-comparisons with the [timing dependencies](campaign/requirements-timing.txt), or configure CMake with

```sh
cmake -S . -B build -DCCMATH_BUILD_BENCHMARKS=ON -DCCM_BENCH_ALL=ON -DCCM_BENCHMARK_COMPARISONS=OFF
```

## Manual workflow

In GitHub Actions, select [Benchmarks](../.github/workflows/bencher.yml) and choose a branch.
Each run measures both x64 and ARM64 with LLVM Clang 18. It includes runtime, constant initialization and MPFR accuracy checks.
The report requires both architectures to finish in the same run attempt on the same revision.
If either job fails, the previous report stays unchanged. Rerun all jobs together so both sets of measurements come from the new attempt.

| Architecture | Standard suite | Paired binary64 workloads |
| --- | --- | --- |
| x64 | Bencher Intel v1 | GitHub Linux x64 with AMD LibM |
| arm64 | GitHub Linux AArch64 | GitHub Linux AArch64 with Arm Optimized Routines |

Only x64 needs Bencher credentials.

Create a public project on [Bencher Free](https://bencher.dev/pricing/).
In the repository’s Actions settings, set the BENCHER_PROJECT variable to the project slug.
Set the BENCHER_API_KEY secret to a [project API key](https://bencher.dev/docs/api/projects/keys/).

Each architecture covers 251 workloads across all 19 generic functions.
The paired workloads compare each generic function with its standard library counterpart on identical inputs.
They include the architecture’s math library where it exports the matching double-precision function.

| Inputs | Generic functions except pow | pow |
| --- | --- | --- |
| common | Four function-specific workloads, an even mix, a 2% alternate mix and the same inputs grouped and shuffled | 12 workloads covering mixes, input order, squares, square roots and four repository workloads |
| hard | Four function-specific hard cases and a shuffled mix of all four | A shuffled hard mix, bases near one, subnormal outputs, exact ties and near midpoints |
| all | All 13 workloads | All 17 workloads |

For example, sqrt covers exact squares and their neighbors, while sin covers angles near multiples of pi and odd multiples of pi/2.
Each paired chart shows medians over 72 rounds and 95% bootstrap intervals. Each call order runs 36 times with two implementations or 12 times with three.
The detailed charts show percentage changes relative to each peer. Function overviews show timings without percentage comparisons.

The standard suite groups common and hard inputs by overload for each function.
Google Benchmark measures mean wall time over nine interleaved repetitions after warmup.
GCEM runs in separate batches. Its timing ratios use CCMath generic from the same batch.

The constant initialization probes compare CCMath generic, available GCEM paths, and a no-math control. Each probe has one warmup and seven alternating timed compiles.

Download the ccmath-benchmarks artifact from the successful workflow run and extract the whole directory.
Open README.md for the function index. It links to separate x64 and ARM64 workload charts and source timings.
The benchmark-evidence archives contain the inputs to the report. A failed run can leave diagnostic evidence without a new report.

Run the constant initialization probes locally.

```sh
python3 benchmarks/campaign/compile_bench.py --compiler clang++ --mode constant-init \
  --direct-ccmath-paths --output compile-results.json
```

## Intel LibM

The x64 workflow includes Intel DPC++ LibM where Intel provides a matching scalar function.

Build the standard comparison on Linux x86-64 with Clang, libimf.so, and its matching libintlc.so.5.

```sh
cmake -S . -B build-clang -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCCMATH_BUILD_BENCHMARKS=ON -DCCMATH_BUILD_TESTS=OFF \
  -DCCM_BENCH_STANDARD_CAMPAIGN=ON -DCCM_BENCHMARK_COMPARISONS=ON \
  -DCCM_BENCH_INTEL_LIBM=/opt/intel/oneapi/compiler/2026.2/lib/libimf.so
cmake --build build-clang --parallel --target ccm_benchmark_standard
build-clang/benchmarks/ccm_benchmark_standard --benchmark_filter='^standard/f64/sin_ordinary/'
```

## Testing methodology

### Accuracy

We check timed inputs and separate edge cases against MPFR or a function-specific reference under round-to-nearest. We report maximum error in ULPs for finite results of matching class, and count class, signed-zero, and integer mismatches separately.
Hosted heatmaps compare measured floating-point outputs with a directed MPFR reference on common and hard inputs. The timing loops exclude MPFR.

### Performance

The native study divides Google Benchmark’s elapsed time per iteration by the number of scalar results in the batch.
The [pow workloads](src/math/power/pow/corpus.json) distinguish compile-time exponents from runtime integer and noninteger exponents.

Each block runs in a fresh process with randomized benchmark order. A pilot sets the confirmatory block count. We exclude warmups, report paired 95% bootstrap intervals for changes in mean time, and apply Holm’s correction to planned comparisons within each suite across compilers.

The native Linux study measures AMD LibM on x86-64 with glibc, AVX2, and FMA.
Native artifacts include figures/benchmarks.md with its PNG charts, timings, and build and host details.

### Pull requests

We time affected public functions against main on the same runner, using identical inputs for each overload.
The report shows median nanoseconds per result and the median percentage change across three paired runs. A positive change means the PR took longer.
