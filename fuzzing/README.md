# Fuzzing

Use an LLVM Clang installation with libFuzzer. From the repository root, configure with its compiler and run the smoke tests.

```bash
cmake --preset ninja-fuzz-debug -DCMAKE_CXX_COMPILER=clang++
cmake --build --preset build-ninja-fuzz-debug
ctest --preset test-ninja-fuzz-debug --output-on-failure
```

The default drivers call the public functions. CCMATH_FUZZ_GENERIC=ON selects the [mapped kernels](shared/fuzz_calls.hpp) for inputs in their domain.

Add a driver ending in _fuzz.cpp to [src/math](src/math/). For example, power_fuzz.cpp builds as ccmath-fuzz-power.
The smoke tests and CI pick up each driver automatically.
