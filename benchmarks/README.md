# Benchmarks

Build the square-root benchmark from the repository root.

```bash
cmake -S . -B out/benchmarks -DCMAKE_BUILD_TYPE=Release -DCCMATH_BUILD_BENCHMARKS=ON -DCCM_BENCH_POWER=ON
cmake --build out/benchmarks --config Release --target ccm_benchmark_sqrt
```

To add a benchmark, put its source under [src/math](src/math/) and register it in the [benchmark module list](../cmake/config/BenchmarkModuleRegistry.cmake). Use the [registration macros](shared/register.hpp) for comparisons or fixed-input profiles. Isolated kernel benchmarks live in [asmlab](../tools/asmlab/bench/).

The [generic kernel benchmarks](src/math/generic/kernels.bench.cpp) build with `CCM_CONFIG_DETERMINISTIC`, so they measure CCMath's own exp, log, trig and pow kernels instead of the platform libm. Enable them with `-DCCM_BENCH_GENERIC=ON` or `-DCCM_BENCH_ALL=ON`.

## CodSpeed

[CodSpeed](https://codspeed.io) runs every benchmark of `ccm_benchmark_all` on each pull request and on `main` ([workflow](../.github/workflows/codspeed.yml)), and reports changes on the pull request. Passing `-DCODSPEED_MODE=simulation` swaps Google Benchmark for [CodSpeed's compatible fork](https://github.com/CodSpeedHQ/codspeed-cpp). In that mode the size sweeps use 8, 64, 512, 4096 and 8192 elements.

To run them locally with the [CodSpeed CLI](https://codspeed.io/docs/cli):

```bash
cmake -S . -B build-codspeed -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCODSPEED_MODE=simulation \
  -DCCMATH_BUILD_BENCHMARKS=ON -DCCM_BENCH_ALL=ON -DCCMATH_BUILD_TESTS=OFF -DCCMATH_BUILD_EXAMPLES=OFF
cmake --build build-codspeed --parallel --target ccm_benchmark_all
codspeed run -m simulation -- sh benchmarks/run-all.sh build-codspeed
```
