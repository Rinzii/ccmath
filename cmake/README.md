# CMake tooling

The [registries](config/) list tests, fuzzers, benchmarks, and examples. The [helpers](helpers/) turn those entries into targets. Put sources that need special compile definitions or glob exclusions in the corresponding CMakeLists.txt.

See [project options](config/UserOptions.cmake), [library options](config/BuildManifest.cmake), and [build presets](../CMakePresets.json) for configuration.
