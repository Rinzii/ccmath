# Development dependencies

CCMath is header-only. Applications can link ccmath::ccmath without external runtime dependencies. Keep the production headers free of the standard cmath header and these third-party packages.

[CMakeLists.txt](CMakeLists.txt) fetches dependencies into the build tree when tests, benchmarks, or the showcase are enabled. Set CCMATH_FIND_GTEST_PACKAGE=ON to use a system GoogleTest installation.

See [rigorous tests](../tests/rigorous/README.md), [proof checks](../tests/proofs/README.md), and [fuzzing](../fuzzing/README.md) for their additional tools.
