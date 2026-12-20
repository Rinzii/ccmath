# Benchmarks

[x64](reports/clang-intel-v1/README.md) | [ARM64](reports/clang-arm64/README.md) | [Function index](reports/README.md#index)

We compare CCMath's generic implementation with the math libraries available on each platform.
For each function, we use the same inputs across all libraries.

## What we measure

For [pow](campaign/pow_inputs.py) and the [other functions](campaign/function_inputs.py), we test both common inputs and cases that are harder to evaluate.

- For **runtime**, we report the mean time after warmup. For paired comparisons, we use each call order equally often and report the median time per call with a confidence interval.
- For **compile time**, we compare each build with one that omits the math calls.
- For **accuracy**, we compare the results with MPFR and report the 99th percentile and maximum error in ULP.

## Boundary fix timings

We timed the public functions and the generic two-argument hypot kernel before and after the boundary fixes in one Compiler Explorer process.
These are median CPU nanoseconds per call across nine batches of 50,000 calls after warmup on Linux x86-64 with glibc 2.39, Clang 18.1.0rc, C++17, -O2 and -frounding-math.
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
The ARM64 build used Apple Clang 21, C++17, -O3 and -ffp-contract=off. The x86-64 runs used the Compiler Explorer configuration above.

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

## Local runs

If you'd like to run the comparisons locally, install the [dependencies](campaign/requirements.txt).
For CCMath alone, install the [timing dependencies](campaign/requirements-timing.txt) and pass `--no-comparisons` to `study.py`.

From the repository root, you can benchmark sin with Clang or measure compile time with GCC.
If g++ points to another compiler, use the path to GCC's C++ driver in the second command.

```sh
python3 benchmarks/campaign/study.py --compiler clang++ --function ccm::sin
python3 benchmarks/campaign/compile_bench.py --compiler g++ --mode constant-init --gcc-builtins --direct-ccmath-paths --output compile-results.json
```

### Intel LibM

On Linux x64, put `libimf.so` and its matching `libintlc.so.5` in the same directory.
Set `INTEL_LIBM_DIR` to that directory and pass the location of `libimf.so` to `study.py`.

```sh
python3 benchmarks/campaign/study.py --compiler clang++ --function ccm::sin --cmake-arg="-DCCM_BENCH_INTEL_LIBM=$INTEL_LIBM_DIR/libimf.so"
```

## Pull requests

For each affected function, we benchmark your branch and the base branch on the same runner.
The report shows the median change in runtime across paired runs. A positive value means your change took longer.
