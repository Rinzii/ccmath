# Library comparisons

Compare accuracy, runtime performance, and compile time with other constexpr math libraries. The full suite requires CMake, Ninja, a C++20 compiler, Python 3, MPFR, and GMP.

```bash
cmake --preset ninja-clang-release-showcase
cmake --build --preset build-ninja-clang-release-showcase
python3 showcase/tools/showcase.py
```

The suite writes to showcase/reports/. The [function list](config/functions.json) names the comparisons. The [path selector](common/ccmath_paths.hpp) skips the SIMD comparison until the SSE2 and NEON implementations are available.
