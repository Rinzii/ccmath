# Library comparisons

We compare CCMath with GCEM on accuracy, runtime, and compile time for each [function in the showcase](config/functions.json).

For the [showcase preset](../CMakePresets.json), you'll need CMake, Ninja, Clang with C++20 support, Python 3, MPFR, and GMP.
Run the following commands from the repository root.

```bash
cmake --preset ninja-clang-release-showcase
cmake --build --preset build-ninja-clang-release-showcase
python3 showcase/tools/showcase.py
```

The script writes summary.json and the individual reports to showcase/reports/.

When comparing runtimes, check [which implementation each test calls](common/ccmath_paths.hpp) on your target.
For example, runtime_rt and runtime_simd can call the same implementation of sqrt.
