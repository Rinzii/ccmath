# CMake tooling

If you're [using CCMath in a CMake project](../README.md#cmake), link your target to [ccmath::ccmath](../CMakeLists.txt).

To include the tests in your build, pass -DCCMATH_BUILD_TESTS=ON when you configure CCMath.
You can also [build the tests separately](../tests/README.md) or [enable the examples and benchmarks](config/DeveloperTargets.cmake).

To change how we build the library, edit the [shared settings](../packaging/library.json) or [CMake templates](../packaging/templates/cmake).
Then [regenerate the build files](../CONTRIBUTING.md#library-build-files).
