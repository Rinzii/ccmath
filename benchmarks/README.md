# Benchmarks

[x64](reports/clang-intel-v1/README.md) | [ARM64](reports/clang-arm64/README.md) | [Function index](reports/README.md#index) | [Workflow run 49209327086](https://github.com/Rinzii/ccmath/actions/runs/49209327086/attempts/1)

CCMath generic is our worst-case baseline. Its software kernels can still use hardware instructions like FMA.

## Manual workflow

Run [Benchmarks](../.github/workflows/bencher.yml) on your branch. Both runners use GCC 13 for constant initialization and LLVM Clang 18 for runtime and accuracy.

| Architecture | Standard suite | Paired workloads |
| --- | --- | --- |
| x64 | Bencher Intel v1 | GitHub Linux x64 with AMD LibM |
| ARM64 | GitHub Linux ARM64 | GitHub Linux ARM64 with Arm Optimized Routines |

For x64, set the BENCHER_PROJECT variable to the public project slug and the BENCHER_API_KEY secret to a [project key](https://bencher.dev/docs/api/projects/keys/).

Both jobs must pass on the same commit in one attempt. On failure, the previous report stays intact. Rerun all jobs.

On main, a successful run opens a PR with both reports for the commit we benchmarked, even if main has moved.
On any branch, download the ccmath-benchmarks artifact and open README.md.

## Testing methodology

We compare CCMath generic, GNU libm, LLVM libm and available vendor libraries on identical inputs.
Each architecture runs 251 common and hard workloads, 17 for [pow](campaign/pow_inputs.py) and 13 for each of the [other 18 functions](campaign/function_inputs.py).

- **Runtime** | Mean wall time over nine interleaved runs after warmup.
- **Paired workloads** | Median time per call and 95% bootstrap intervals over 288 rounds with balanced call order.
- **Compile time** | Seven alternating builds after warmup. We compare CCMath generic, GCC builtins, GCEM and a no-math control on the same 64 inputs. We omit unsupported cases per library.
- **Accuracy** | P99 and maximum ULP error against MPFR, measured separately.

## Local runs

Install the [dependencies](campaign/requirements.txt) and run from the repository root.

```sh
python3 benchmarks/campaign/study.py --compiler clang++ --function ccm::sin
python3 benchmarks/campaign/compile_bench.py --compiler g++-13 --mode constant-init \
  --gcc-builtins --direct-ccmath-paths --repetitions 7 --output compile-results.json
```

For CCMath alone, install the [timing dependencies](campaign/requirements-timing.txt) and pass --no-comparisons to study.py.

### Intel LibM

On Linux x64, keep libimf.so and its matching libintlc.so.5 in the same directory.

```sh
python3 benchmarks/campaign/study.py --compiler clang++ --function ccm::sin \
  --cmake-arg=-DCCM_BENCH_INTEL_LIBM=/opt/intel/oneapi/compiler/2026.2/lib/libimf.so
```

## Pull requests

We compare affected functions against main on the same runner. The report shows the median change over three paired runs. Positive means slower.
