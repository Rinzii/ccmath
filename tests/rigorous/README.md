# Rigorous tests

The rigorous suite runs conformance tests by default.
If you're [testing a change to a math function](../../CONTRIBUTING.md#testing-math-changes), also compare your results with an independent reference.

- For exceptional inputs and long double behavior, use MPFR (-DCCMATH_ENABLE_MPFR_TESTS=ON).
- For regular finite inputs in all four IEEE rounding modes, use CORE-MATH (-DCCMATH_ENABLE_COREMATH_TESTS=ON).

For either option, make sure pkg-config can find GMP and MPFR. Both suites use CORE-MATH as an independent reference for binary32 and binary64 transcendental functions, including in directed rounding modes. CMake fetches the pinned revision if you don't have it installed.

On Windows with MSVC, install the Visual Studio C++ Clang tools or point `CCMATH_COREMATH_ROOT` at a prebuilt installation with `include/crmath.h` and `lib/coremath_oracle.lib`. Only the fetched CORE-MATH C sources use clang-cl. The test executables still use MSVC.

## Running the tests

Run these commands from the repository root. To include MPFR or CORE-MATH, add the corresponding option above to the first command.

```bash
cmake -S tests -B out/tests -DCMAKE_BUILD_TYPE=Release -DCCMATH_BUILD_RIGOROUS_TESTS=ON
cmake --build out/tests --config Release --parallel --target ccmath-ctest-rigorous
```

Once you've built the tests, you can rerun them with CTest.

```sh
ctest --test-dir out/tests -C Release -L rigorous --output-on-failure
```

## Adding a test

Put conformance tests in [tests/conformance](../conformance/).
If you're testing a subset of a module or need special compiler settings, register the tests in [CMakeLists.txt](CMakeLists.txt).

If you're adding a comparison, [register it with the other reference tests](../cmake/OracleCampaignRegistry.cmake).
You can also [measure the error of a function](../shared/oracle/README.md#measuring-ulp-error) or [run the proof checks](../proofs/README.md).
