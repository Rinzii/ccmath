<p align="center">
  <img src="docs/resources/ccmath_logo_white.png" width="320" alt="CCMath">
</p>

# CCMath

[![Release](https://img.shields.io/github/v/release/Rinzii/ccmath?include_prereleases&sort=semver&label=release)](https://github.com/Rinzii/ccmath/releases)
[![License](https://img.shields.io/badge/License-Apache%202.0%20WITH%20LLVM--exception-blue.svg)](LICENSE)
[![CI](https://github.com/Rinzii/ccmath/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Rinzii/ccmath/actions/workflows/ci.yml)
[![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/Rinzii/ccmath/badge)](https://securityscorecards.dev/viewer/?uri=github.com/Rinzii/ccmath)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/9402/badge)](https://www.bestpractices.dev/projects/9402)
[![Discord](https://img.shields.io/discord/1286067628456284244?label=Discord)](https://discord.gg/p3mVxAbdmc)

CCMath is a header-only, `constexpr` drop-in replacement for the C++ standard mathematics library (`<cmath>`), supporting C++17 and later. It is designed with
an emphasis on numerical accuracy, runtime performance, standards conformance, and portability.

## Features

- Constant-expression evaluation in C++17 and later.
- Optimized runtime implementations.
- Correct rounding and documented ULP error bounds.
- C and C++ standards conformance as a design goal.
- Cross-platform and multi-compiler support.
- CMake, Meson, and Premake integration.

## Quick start

```cpp
#include <ccmath/ccmath.hpp>

static_assert(ccm::sqrt(25.0) == 5.0);

double distance_from_origin(double x, double y)
{
    return ccm::hypot(x, y);
}
```

## Installation

### CMake

```cmake
include(FetchContent)

FetchContent_Declare(
    ccmath
    GIT_REPOSITORY https://github.com/Rinzii/ccmath.git
        GIT_TAG v0.3.0
)

FetchContent_MakeAvailable(ccmath)

target_link_libraries(main PRIVATE ccmath::ccmath)
```

### Manual integration

Add the [include directory](include) to your project's header search path.

### Other build systems

See [Meson](meson.build) and [Premake](premake5.lua) for consumer integration. CCMath's tests and development tools use CMake.

## Supported platforms

| Operating system | Architecture                                  | Compilers tested                                | CI coverage |
|------------------|-----------------------------------------------|-------------------------------------------------|-------------|
| Linux (Ubuntu)   | x86-64                                        | GCC, Clang, AMD AOCC, Intel ICX, NVIDIA HPC SDK | Native      |
| Linux (Ubuntu)   | ARM64                                         | GCC, Clang                                      | Native      |
| Linux            | 32-bit Arm (hard-float), 64-bit RISC-V, s390x | GCC                                             | QEMU        |
| Debian 13        | x86-64, PowerPC64 (little-endian)             | GCC                                             | QEMU        |
| FreeBSD 14.4     | x86-64, PowerPC64 (big-endian)                | Clang                                           | QEMU        |
| OpenBSD 8.0      | x86-64                                        | Clang                                           | QEMU        |
| NetBSD 11.1      | x86-64                                        | GCC                                             | QEMU        |
| macOS            | x86-64 (Intel)                                | Apple Clang                                     | Native      |
| macOS            | ARM64 (Apple silicon)                         | Apple Clang, GCC                                | Native      |
| iOS Simulator    | ARM64                                         | Apple Clang                                     | Native      |
| Android (API 24) | x86-64                                        | Android NDK Clang                               | QEMU        |
| Windows          | x86-64                                        | MSVC, clang-cl, MinGW-w64 GCC                   | Native      |
| Windows          | ARM64                                         | MSVC                                            | Native      |

On Debian PowerPC64LE, CI uses GCC's -mabi=ieeelongdouble option. The default IBM double-double ABI is unsupported.

| Build-only CI target                 | Architecture | Compiler                     |
|--------------------------------------|--------------|------------------------------|
| Android (API 24)                     | ARM64        | Android NDK Clang            |
| iOS device                           | ARM64        | Apple Clang                  |
| Linux (Ubuntu)                       | x86-64       | EDG (GNU compatibility mode) |
| Freestanding C++17 on Linux (Ubuntu) | x86-64       | GCC                          |

## Compiler support

CCMath requires C++17 or later and compiler support for `__builtin_bit_cast` in constant expressions.

| Compiler           | Minimum version                          |
|--------------------|------------------------------------------|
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

## Accuracy and conformance

CCMath aims for correctly rounded results across all four standard floating-point rounding modes and conformance with C and C++ requirements for special values,
domain errors, and range errors.

| Classification               | Description                                                                 |
|------------------------------|-----------------------------------------------------------------------------|
| Correctly rounded, all modes | Correctly rounded in all four standard rounding modes.                      |
| Correctly rounded, nearest   | Correctly rounded under round-to-nearest, ties-to-even.                     |
| Bounded error                | Documented error bound of at most 4 ULP until correct rounding is achieved. |

| Document                                   | Description                              |
|--------------------------------------------|------------------------------------------|
| [Implementation status](docs/STATUS.md)    | Function availability and progress.      |
| [Rounding status](docs/ROUNDING_STATUS.md) | Per-function rounding-mode coverage.     |
| [ULP status](docs/ULP_STATUS.md)           | Error bounds and numerical measurements. |

## Performance

The [benchmark suite](benchmarks) compares runtime performance against the platform's mathematical library (`libm`).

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
[Ian Pike and CCMath contributors, "CCMath", version 0.3.0, 2026](https://github.com/Rinzii/ccmath/releases/tag/v0.3.0).

<details>
<summary>BibTeX</summary>

```bibtex
@software{Pike_CCMath_0_3_0,
  author  = {Pike, Ian and {CCMath contributors}},
  title   = {{CCMath}},
  version = {0.3.0},
  year    = {2026},
  url     = {https://github.com/Rinzii/ccmath/releases/tag/v0.3.0}
}
```

</details>

The Zenodo concept DOI represents all versions of CCMath. Please cite the DOI for the version used in your publication.
For versions without a DOI, cite the GitHub release URL. [Citation metadata](CITATION.cff).

## License

[Apache License 2.0 with LLVM exceptions](LICENSE) (`Apache-2.0 WITH LLVM-exception`).

## Acknowledgments

CCMath draws on algorithmic and numerical validation work from LLVM libc, GCC, CORE-MATH, glibc, and OpenLibm.
