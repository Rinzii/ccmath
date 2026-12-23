# Fuzzing

You'll need Ninja and LLVM Clang with libFuzzer. Also make sure pkg-config can find GMP and MPFR.
If clang++ points to another compiler, set CMAKE_CXX_COMPILER to the full path to LLVM's clang++.

The fuzzers call the public functions by default.
To test the [generic kernels](shared/fuzz_calls.hpp) directly, add `-DCCMATH_FUZZ_GENERIC=ON` to the first command.
The generic build also checks sine, cosine, tangent, expm1, log1p and long double power.
Where a kernel has a restricted domain, the public entry point handles exceptional inputs.

From the repository root, build the fuzzers and run the smoke tests.

```bash
cmake --preset ninja-fuzz-debug -DCMAKE_CXX_COMPILER=clang++
cmake --build --preset build-ninja-fuzz-debug
ctest --preset test-ninja-fuzz-debug --output-on-failure
```

To add a fuzzer, put a file ending in `*_fuzz.cpp` in [src/math](src/math/).
CMake picks it up automatically and includes it in the smoke tests. For example, `power_fuzz.cpp` becomes ccmath-fuzz-power.
