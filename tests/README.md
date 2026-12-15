# Tests

Build from the repository root with CMake 3.20 or newer. The test project only needs the tests and include directories. It fetches GoogleTest by default.

```sh
cmake -S tests -B out/tests -DCMAKE_BUILD_TYPE=Release
cmake --build out/tests --config Release --parallel --target ccmath-ctest-simple
```

Set CCMATH_FIND_GTEST_PACKAGE=ON to use an installed GoogleTest. To test a different header tree, set CCMATH_INCLUDE_DIR to the directory containing ccmath.
The standalone project accepts the same [library options](cmake/LibraryOptions.cmake) as the root build.

Add files ending in _test.cpp to the matching [math family](src/math/), [extension suite](src/ext/), or [internal suite](src/math/internal/). Register new
families and tests with special compile flags in [unit/CMakeLists.txt](unit/CMakeLists.txt).

Put expensive conformance checks and oracle campaigns in the [rigorous suite](rigorous/README.md). Comparisons with the platform math library check agreement with that implementation.
