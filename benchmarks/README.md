# Benchmarks

The standard suite measures [ccmath/math](../include/ccmath/math/) against available peers on identical inputs.
The coverage report identifies each measured implementation and gives the reason for unavailable [workloads](src/standard/families/).
The standard suite includes explicit CCMath builtin and generic paths for 19 scalar operations where supported.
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

In GitHub Actions, select Benchmarks, choose a branch, and run the workflow. The default compares GCC, Clang 18, and Intel oneAPI icpx. Select one compiler or function for a shorter run.
Bencher Intel v1 runs the runtime, GCC compiler-cost, and MPFR accuracy jobs. GitHub builds the images and renders the PDF from the completed Bencher reports.
Artifacts include one PDF and the per-compiler evidence. The PDF charts standard-suite comparisons with explicit CCMath paths. Additional pow and legacy suite measurements are in the evidence.

The input_profile setting selects common inputs, hard inputs, or both. GCEM runs in separate batches with matched CCMath paths where available. Charts display the reported guest CPU and compiler.
Runtime uses Google Benchmark with nine interleaved repetitions after warmup. The hosted run stores wall-time statistics to fit the Bencher Free quota. All timing charts show mean wall time.

The compiler probes use GCC to compare supported scalar CCMath paths, available GCEM paths, and a no-math control. Select runtime, constant-init, or both for compile_measurements. Each probe has one warmup and seven alternating timed compiles.
Clang and icpx compiler-cost probes and MSVC measurements are outside the hosted matrix.

Regenerate the PDF from downloaded evidence directories from the same commit.

```sh
python -m pip install -r benchmarks/campaign/requirements-report.txt
python benchmarks/campaign/report.py \
  --evidence bencher-evidence-gcc --evidence bencher-evidence-clang --evidence bencher-evidence-icpx \
  --output ccmath-benchmarks.pdf
```

Run both locally with this command.

```sh
python3 benchmarks/campaign/compile_bench.py --compiler clang++ --direct-ccmath-paths --output compile-results.json
```

## Intel oneAPI

The hosted workflow includes Intel DPC++ LibM where it exports a matching scalar function. The intel_libm setting controls availability in GCC and Clang runs. The icpx run always includes it.
Peer C libraries built from source use GCC. Bencher records the icpx harness separately under intel-v1-icpx.

Build the standard comparison on Linux x86-64 with the matching [Intel compiler installed](https://www.intel.com/content/www/us/en/developer/tools/oneapi/dpc-compiler-download.html).

```sh
cmake -S . -B build-icpx -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc \
  -DCMAKE_CXX_COMPILER=/opt/intel/oneapi/compiler/2026.2/bin/icpx \
  -DCMAKE_BUILD_RPATH=/opt/intel/oneapi/compiler/2026.2/lib \
  -DCCMATH_BUILD_BENCHMARKS=ON -DCCMATH_BUILD_TESTS=OFF \
  -DCCM_BENCH_STANDARD_CAMPAIGN=ON -DCCM_BENCHMARK_COMPARISONS=ON \
  -DCCM_BENCH_INTEL_LIBM=/opt/intel/oneapi/compiler/2026.2/lib/libimf.so
cmake --build build-icpx --parallel --target ccm_benchmark_standard
build-icpx/benchmarks/ccm_benchmark_standard --benchmark_filter='^standard/f64/sin_ordinary/'
```

## Testing methodology

### Accuracy

We check timed inputs and separate edge cases against MPFR or a function-specific reference under round-to-nearest. We report maximum error in ULPs for finite results of matching class, and count class, signed-zero, and integer mismatches separately.
Hosted heatmaps compare measured floating-point outputs with a directed MPFR reference on common and hard inputs. MPFR runs only in the accuracy job.

### Performance

The native study divides Google Benchmark’s elapsed time per iteration by the number of scalar results in the batch.
The [pow workloads](src/math/power/pow/corpus.json) distinguish compile-time exponents from runtime integer and noninteger exponents.

Each block runs in a fresh process with randomized benchmark order. A pilot sets the confirmatory block count. We exclude warmups, report paired 95% bootstrap intervals for changes in mean time, and apply Holm’s correction to planned comparisons within each suite across compilers.

We measure AMD LibM natively on x86-64 Linux with glibc, AVX2, and FMA.
Native artifacts include PDF and PNG plots, timings, and build and host details.

### Pull requests

We time affected public functions against main on the same runner, using identical inputs for each overload.
The report shows median nanoseconds per result and the median percentage change across three paired runs. A positive change means the PR took longer.
