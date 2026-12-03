# Benchmarks

Build the square-root benchmark from the repository root.

```bash
cmake -S . -B out/benchmarks -DCMAKE_BUILD_TYPE=Release -DCCMATH_BUILD_BENCHMARKS=ON -DCCM_BENCH_POWER=ON
cmake --build out/benchmarks --config Release --target ccm_benchmark_sqrt
```

To add a benchmark, put its source under [src/math](src/math/) and register it in the [benchmark module list](../cmake/config/BenchmarkModuleRegistry.cmake). Use the [registration macros](shared/register.hpp) for comparisons or fixed-input profiles. Isolated kernel benchmarks live in [asmlab](../tools/asmlab/bench/).
