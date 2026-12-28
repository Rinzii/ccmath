<p align="center">
  <img src="docs/resources/ccmath-logo.svg" width="512" alt="CCMath">
</p>

# CCMath

[![Release](https://img.shields.io/github/v/release/Rinzii/ccmath?include_prereleases&sort=semver&label=release)](https://github.com/Rinzii/ccmath/releases)
[![License](https://img.shields.io/badge/License-Apache%202.0%20WITH%20LLVM--exception-blue.svg)](LICENSE)
[![CI](https://github.com/Rinzii/ccmath/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Rinzii/ccmath/actions/workflows/ci.yml)
[![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/Rinzii/ccmath/badge)](https://securityscorecards.dev/viewer/?uri=github.com/Rinzii/ccmath)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/9402/badge)](https://www.bestpractices.dev/projects/9402)

CCMath is a header-only, `constexpr` drop-in replacement for the C++ standard mathematics library (`<cmath>`), supporting C++17 and later. It is designed with
an emphasis on numerical accuracy, runtime performance, standards conformance, and portability.

## Features

- API modeled on the C++ standard library’s `<cmath>` to be a drop in replacement.
- Built on C++17 and tested for compatibility with C++20, C++23, and C++26.
- CCMath implements its math functions at compile time and at runtime without calling the system math functions.
- SIMD support for AVX2, SSE2, and NEON with [optional runtime CPU detection](docs/CPU_TARGETS.md).
- Optional [deterministic mode](docs/DETERMINISTIC.rst) for bit-identical <code>float</code> and <code>double</code> results across platforms.
- Tested for accuracy against MPFR and C++ standard library implementations.
- Aims for correctly rounded results in all four standard floating-point rounding modes.

## Benchmarks

[Full benchmark report (PDF)](benchmarks/reports/ccmath-benchmarks.pdf)

[![Throughput and latency by function and library](benchmarks/reports/comparison.svg)](benchmarks/reports/ccmath-benchmarks.pdf)

## Accuracy and conformance

CCMath aims for correctly rounded results across all four standard floating-point rounding modes and conformance with C and C++ requirements for special values,
domain errors, and range errors.

| Document                                   | Description                              |
| ------------------------------------------ | ---------------------------------------- |
| [Implementation status](docs/STATUS.md)    | Function availability and progress.      |
| [Rounding status](docs/ROUNDING_STATUS.md) | Per-function rounding-mode coverage.     |
| [ULP status](docs/ULP_STATUS.md)           | Error bounds and numerical measurements. |

## Quick start

Copy [include/ccmath](include/ccmath) into your project. If the folder sits beside your source file, include it directly.

```cpp
#include "ccmath/ccmath.hpp"

static_assert(ccm::sqrt(25.0) == 5.0);

double distance_from_origin(double x, double y)
{
    return ccm::hypot(x, y);
}
```

The headers use relative paths. You can move or rename the folder without a configure step or compiler include flags.
To keep the usual angle bracket includes you can also add the parent directory to the include path.

```sh
c++ -std=c++17 -Iinclude -c main.cpp
```

> [!IMPORTANT]
> Use the same CCMath options and target instruction set in every translation unit.
> Both affect [which inline definitions your program uses](SECURITY.md#using-ccmath-with-untrusted-input).

## Installation

<details>
<summary><a name="cmake"></a>CMake</summary>

After defining your executable you can then link CCMath.

```cmake
add_subdirectory(subprojects/ccmath)
target_link_libraries(main PRIVATE ccmath::ccmath)
```

You can also [import CCMath as a C++20 module](docs/MODULES.md).

To download a release during configuration you can also use FetchContent.

```cmake
include(FetchContent)
FetchContent_Declare(ccmath
    GIT_REPOSITORY https://github.com/Rinzii/ccmath.git
    GIT_TAG v0.4.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(ccmath)
target_link_libraries(main PRIVATE ccmath::ccmath)
```

</details>

<details>
<summary><a name="msbuild"></a>MSBuild</summary>

Import the property sheet in your .vcxproj after Microsoft.Cpp.props.

```xml
<Import Project="subprojects\ccmath\ccmath.props" />
```

To enable [deterministic mode](docs/DETERMINISTIC.rst), set the property when building the project.

```bat
msbuild main.vcxproj /p:CCMATH_DETERMINISTIC=true
```

</details>

<details>
<summary><a name="meson"></a>Meson</summary>

Add the local dependency in meson.build.

```meson
ccmath = subproject('ccmath').get_variable('ccmath_dep')
executable('main', 'main.cpp', dependencies: ccmath)
```

</details>

<details>
<summary><a name="premake"></a>Premake</summary>

Include the script once and call ccmath.use() in each project that uses CCMath.

```lua
include("subprojects/ccmath/premake5.lua")

project "main"
    ccmath.use()
```

</details>

<details>
<summary><a name="bazel"></a>Bazel</summary>

Point MODULE.bazel at your local copy.

```python
bazel_dep(name = "ccmath")
bazel_dep(name = "rules_cc", version = "0.2.30")
local_path_override(module_name = "ccmath", path = "subprojects/ccmath")
```

Use the ccmath helper in BUILD.bazel to apply compiler flags to cc_binary, cc_library, or cc_test.

```starlark
load("@ccmath//:ccmath.bzl", "ccmath")
load("@rules_cc//cc:cc_binary.bzl", "cc_binary")

ccmath(cc_binary, name = "main", srcs = ["main.cpp"])
```

```sh
bazel build --define ccmath_deterministic=true //:main
```

A direct dependency on @ccmath supplies the headers and preprocessor definitions only.

</details>

## Supported platforms

### Native

| Platform      | x86-64 | ARM64 |
| ------------- | :----: | :---: |
| Windows       |   ✓    |   ✓   |
| Ubuntu Linux  |   ✓    |   ✓   |
| macOS         |   ✓    |   ✓   |
| iOS Simulator |        |   ✓   |

### Emulated

|                  | x86-64 | Arm32 (hard-float) | RISC-V 64 | s390x | PowerPC64 (BE) | PowerPC64 (LE) | wasm32 | wasm64 |
| ---------------- | :----: | :----------------: | :-------: | :---: | :------------: | :------------: | :----: | :----: |
| Linux            |        |         ✓          |     ✓     |   ✓   |                |                |        |        |
| Debian 13        |   ✓    |                    |           |       |                |       ✓        |        |        |
| FreeBSD 14.4     |   ✓    |                    |           |       |       ✓        |                |        |        |
| OpenBSD 8.0      |   ✓    |                    |           |       |                |                |        |        |
| NetBSD 11.1      |   ✓    |                    |           |       |                |                |        |        |
| Android (API 24) |   ✓    |                    |           |       |                |                |        |        |
| Emscripten       |        |                    |           |       |                |                |   ✓    |   ✓    |
| WASI             |        |                    |           |       |                |                |   ✓    |        |

On Debian PowerPC64LE, CI uses GCC's -mabi=ieeelongdouble option. The default IBM double-double ABI is unsupported at this time.

## Compiler support

> [!NOTE]
> CCMath requires C++17 or later and compiler support for <code>__builtin_bit_cast</code>.

| Compiler           | Minimum version                          |
| ------------------ | ---------------------------------------- |
| GCC                | 11.1.0                                   |
| Clang              | 9.0.0<sup>‡</sup>                        |
| Apple Clang        | 12.0.0<sup>*</sup>                       |
| MSVC               | 19.27                                    |
| AMD AOCC           | 3.2.0<sup>†</sup>                        |
| Intel oneAPI (ICX) | 2021.1.2<sup>†</sup>                     |
| NVIDIA HPC SDK     | 22.7<sup>†</sup>                         |
| EDG                | 6.5<sup>†</sup> (GNU compatibility mode) |

<sup>*</sup> Tested on x86-64 with the Command Line Tools for Xcode 12.4.

<sup>†</sup> Oldest available version verified on Compiler Explorer. Earlier versions may work.

<sup>‡</sup> Constant-expression support for `__builtin_bit_cast` also verified targeting Apple's x86-64 and ARM64 ABIs.

## Testing and validation

CCMath uses unit tests, oracle comparisons, and differential fuzzing to validate numerical accuracy and implementation behavior.

- [Test guide](tests/README.md)
- [Differential fuzzing](fuzzing)

## Contributing

- [Contributing guide](CONTRIBUTING.md)
- [Project conventions](CONVENTIONS.md)
- [Guide to implementing math functions](docs/approximating_functions/APPROXIMATING_FUNCTIONS.pdf)
- [Issue tracker](https://github.com/Rinzii/ccmath/issues)
- [Security policy](SECURITY.md)
- [Code of conduct](CODE_OF_CONDUCT.md)

## Cite this work

If CCMath contributes to a project that leads to a scientific publication, please acknowledge this fact by citing
[Ian Pike and CCMath contributors, "CCMath", version 0.4.0, 2026](https://github.com/Rinzii/ccmath/releases/tag/v0.4.0).

<details>
<summary>BibTeX</summary>

```bibtex
@software{Pike_CCMath_0_4_0,
  author  = {Pike, Ian and {CCMath contributors}},
  title   = {{CCMath}},
  version = {0.4.0},
  year    = {2026},
  url     = {https://github.com/Rinzii/ccmath/releases/tag/v0.4.0}
}
```

</details>

The Zenodo concept DOI represents all versions of CCMath. Please cite the DOI for the version used in your publication.
For versions without a DOI, cite the GitHub release URL. [Citation metadata](CITATION.cff).

## License

[Apache License 2.0 with LLVM exceptions](LICENSE) (`Apache-2.0 WITH LLVM-exception`).

## Acknowledgments

CCMath draws on algorithmic and numerical validation work from LLVM libc, GCC, CORE-MATH, glibc, and OpenLibm.
