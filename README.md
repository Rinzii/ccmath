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
- [AVX2, SSE2, and optional runtime CPU detection](docs/CPU_TARGETS.md) on x86.
- Optional [deterministic mode](docs/DETERMINISTIC.rst) for bit-identical <code>float</code> and <code>double</code> results across platforms.
- Tested for accuracy against MPFR and C++ standard library implementations.
- Aims for correctly rounded results in all four standard floating-point rounding modes.

## Benchmarks

[Benchmark explorer](https://ccmath.readthedocs.io/en/latest/benchmarks.html) | [Full report (PDF)](benchmarks/reports/ccmath-benchmarks.pdf) | [Methodology](benchmarks)

Median time per call over 12 paired runs with common double-precision inputs. The full report includes GNU libm, LLVM libm, Arm Optimized Routines, musl, CORE-MATH, AMD LibM, Intel LibM and OpenLibm.

[![Throughput and latency by function and library](benchmarks/reports/comparison.svg)](https://ccmath.readthedocs.io/en/latest/#benchmarks)

<details>
<summary>Batch time and latency in ns/call</summary>

Speed change compares direct calls with CCMath default. GNU libm and its CCMath baseline use the same function pointer loop. +25% means 1.25× as fast. −50% means half as fast.

| Function | Measurement | CCMath default | CCMath generic | CCMath deterministic | libstdc++ 14 (20240908) | CCMath via pointer | GNU libm |
|---|---|---:|---:|---:|---:|---:|---:|
| sin | Batch | 8.85 | 10.6 (−16.3%) | 30.8 (−71.3%) | 8.85 (0%) | 9.15 | 8.87 (+3.1%) |
| sin | Latency | 19.5 | 29 (−32.9%) | 32.5 (−40.1%) | 19.5 (0%) | 19.5 | 19.5 (0%) |
| cos | Batch | 10.3 | 14 (−26.2%) | 36.1 (−71.5%) | 10.3 (+0.2%) | 10.6 | 10.3 (+3.3%) |
| cos | Latency | 23 | 34.6 (−33.6%) | 37.4 (−38.6%) | 23 (0%) | 23 | 23 (0%) |
| sqrt | Batch | 1.95 | 6.58 (−70.3%) | 1.96 (−0.4%) | 1.95 (0%) | 1.96 | 2.29 (−14.5%) |
| sqrt | Latency | 9.34 | 21.8 (−57.1%) | 9.66 (−3.3%) | 9.31 (+0.2%) | 9.32 | 9.4 (−0.9%) |
| pow | Batch | 12.2 | 38.9 (−68.6%) | 58.4 (−79.3%) | 10.3 (+18.5%) | 11.1 | 10.5 (+6%) |
| pow | Latency | 28.5 | 54.6 (−47.9%) | 58.6 (−51.4%) | 28.3 (+0.5%) | 28.1 | 28 (+0.6%) |
| exp | Batch | 3.67 | 2.72 (+35.4%) | 2.91 (+26.6%) | 3.2 (+14.9%) | 7.04 | 3.73 (+88.7%) |
| exp | Latency | 12.3 | 12.3 (−0.2%) | 12.5 (−1.5%) | 12.4 (−0.6%) | 12.4 | 12.3 (+1.1%) |
| log | Batch | 6.2 | 4.82 (+28.8%) | 6.13 (+1.1%) | 4.72 (+31.3%) | 8.8 | 4.89 (+79.7%) |
| log | Latency | 20 | 20.9 (−4.5%) | 22.5 (−11.3%) | 18.4 (+8.4%) | 20 | 18.4 (+8.8%) |
| hypot | Batch | 4.91 | 3.76 (+30.4%) | 3.97 (+23.9%) | 4.89 (+0.3%) | 5.74 | 4.99 (+14.7%) |
| hypot | Latency | 20.7 | 16.4 (+26.2%) | 16.6 (+24.9%) | 20.7 (+0.1%) | 20.7 | 20.7 (+0.1%) |

</details>

12 runners / 5 CPU models / Linux x64, Clang 18.1.3 / glibc 2.39 / 2026-12-21 / c939e345fcaf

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
To keep the usual angle-bracket includes, add the parent directory to the include path.

```sh
c++ -std=c++17 -Iinclude -c main.cpp
```

Use the same CCMath options and target instruction set in every translation unit.
Both affect [which inline definitions your program uses](SECURITY.md#using-ccmath-with-untrusted-input).

## Installation

### CMake

After defining your executable, link CCMath from a local checkout.

```cmake
add_subdirectory(subprojects/ccmath)
target_link_libraries(main PRIVATE ccmath::ccmath)
```

To download a release during configuration, use FetchContent.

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

### MSBuild

Import the property sheet in your .vcxproj after Microsoft.Cpp.props.

```xml
<Import Project="subprojects\ccmath\ccmath.props" />
```

To enable [deterministic mode](docs/DETERMINISTIC.rst), set the property when building the project.

```bat
msbuild main.vcxproj /p:CCMATH_DETERMINISTIC=true
```

### Meson

Add the local dependency in meson.build.

```meson
ccmath = subproject('ccmath').get_variable('ccmath_dep')
executable('main', 'main.cpp', dependencies: ccmath)
```

### Premake

Include the script once and call ccmath.use() in each project that uses CCMath.

```lua
include("subprojects/ccmath/premake5.lua")

project "main"
    ccmath.use()
```

### Bazel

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

## Supported platforms

### Native and WebAssembly

|               | x86-64 | ARM64 | wasm32 | wasm64 |
| ------------- | :----: | :---: | :----: | :----: |
| Windows       |   ✓    |   ✓   |        |        |
| Ubuntu Linux  |   ✓    |   ✓   |        |        |
| macOS         |   ✓    |   ✓   |        |        |
| iOS Simulator |        |   ✓   |        |        |
| Emscripten    |        |       |   ✓    |   ✓    |
| WASI          |        |       |   ✓    |        |

### QEMU

|                  | x86-64 | Arm32 (hard-float) | RISC-V 64 | s390x | PowerPC64 (BE) | PowerPC64 (LE) |
| ---------------- | :----: | :----------------: | :-------: | :---: | :------------: | :------------: |
| Linux            |        |         ✓          |     ✓     |   ✓   |                |                |
| Debian 13        |   ✓    |                    |           |       |                |       ✓        |
| FreeBSD 14.4     |   ✓    |                    |           |       |       ✓        |                |
| OpenBSD 8.0      |   ✓    |                    |           |       |                |                |
| NetBSD 11.1      |   ✓    |                    |           |       |                |                |
| Android (API 24) |   ✓    |                    |           |       |                |                |

On Debian PowerPC64LE, CI uses GCC's -mabi=ieeelongdouble option. The default IBM double-double ABI is unsupported at this time.

## Compiler support

CCMath requires C++17 or later and compiler support for `__builtin_bit_cast` in constant expressions.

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
