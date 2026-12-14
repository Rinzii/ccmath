# CMake tooling

The [library target](../CMakeLists.txt) uses the headers directly. [Regenerate it](../CONTRIBUTING.md#library-build-files) with the other library build files.

The [test project](../tests/README.md) builds independently. The [developer targets](config/DeveloperTargets.cmake) also expose it from the repository root.
Each optional project owns its build rules. See [adding files](../CONTRIBUTING.md#adding-files) for the naming conventions.
