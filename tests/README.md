# Tests

Run the unit suite from a configured, built test directory.

```bash
ctest -C Debug -L simple --output-on-failure
```

Add files ending in _test.cpp to the matching [math family](src/math/), [extension suite](src/ext/), or [internal suite](src/math/internal/). Reconfigure to pick up new files. Register new families in the [unit registry](../cmake/config/TestModuleRegistry.cmake) and tests with special compile flags in [unit/CMakeLists.txt](unit/CMakeLists.txt).

Put expensive conformance checks and oracle campaigns in the [rigorous suite](rigorous/README.md). Comparisons with the platform math library check agreement with that implementation.
