# Tests

To [build the unit tests separately](CMakeLists.txt), you only need CCMath's tests and include directories.

CMake fetches GoogleTest by default. If you already have it installed, add `-DCCMATH_FIND_GTEST_PACKAGE=ON` to the first command.

From the repository root, build and run the unit tests with the following commands.

```sh
cmake -S tests -B out/tests -DCMAKE_BUILD_TYPE=Release
cmake --build out/tests --config Release --parallel --target ccmath-ctest-simple
```

To test another copy of CCMath, set CCMATH_INCLUDE_DIR to the directory containing ccmath/ccmath.hpp.
You can also use the same [library options](cmake/LibraryOptions.cmake) as in the root build.

## Adding a test

Put your test alongside the other tests for that [math function](src/math/), [extension](src/ext/), or [internal helper](src/math/internal/).
End the file name with _test.cpp.
If you're adding a test family or your tests need special compiler settings, register them in [unit/CMakeLists.txt](unit/CMakeLists.txt).

For comparisons against an independent reference or more expensive conformance checks, use the [rigorous tests](rigorous/README.md).

## Checking for calls to system math functions

The [dependency check](independence/check.py) compiles the public headers without the system math headers.
It also checks the object files and executables for calls the compiler might have added.
Calls to access errno or the floating-point environment are allowed.

```sh
python3 tests/independence/check.py --headers --profile default freestanding deterministic
```

Use --object-only when cross-compiling. On Linux and Windows, add --minimal-link to also check the freestanding build without the usual runtime libraries.
