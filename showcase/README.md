# Library comparisons

Compare accuracy, runtime performance, and compile time with other constexpr math libraries. The full suite requires CMake, Ninja, a C++20 compiler, Python 3, MPFR, and GMP.

```bash
cmake --preset ninja-clang-release-showcase
cmake --build --preset build-ninja-clang-release-showcase
python3 showcase/tools/showcase.py
```

The suite writes to showcase/reports/. The [function list](config/functions.json) names the comparisons.
For sqrt, runtime_rt uses SSE2 or AArch64 NEON when enabled. The [accuracy selector](common/ccmath_paths.hpp)
accepts runtime_simd for that same implementation and skips it when unavailable.
