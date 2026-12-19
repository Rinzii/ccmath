# Benchmarks

[x64](reports/clang-intel-v1/README.md) | [ARM64](reports/clang-arm64/README.md) | [Function index](reports/README.md#index)

We compare CCMath's generic implementation with the math libraries available on each platform.
For each function, we use the same inputs across all libraries.

## What we measure

For [pow](campaign/pow_inputs.py) and the [other functions](campaign/function_inputs.py), we test both common inputs and cases that are harder to evaluate.

- For **runtime**, we report the mean time after warmup. For paired comparisons, we use each call order equally often and report the median time per call with a confidence interval.
- For **compile time**, we compare each build with one that omits the math calls.
- For **accuracy**, we compare the results with MPFR and report the 99th percentile and maximum error in ULP.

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
