<img src="docs/resources/ccmath_logo_white.png" style="width: 35%;" alt="CCMath Logo">

# CCMath

[![Release](https://img.shields.io/github/v/release/Rinzii/ccmath?sort=semver&label=release)](https://github.com/Rinzii/ccmath/releases/latest)
[![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/Rinzii/ccmath/badge)](https://securityscorecards.dev/viewer/?uri=github.com/Rinzii/ccmath)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/9402/badge)](https://www.bestpractices.dev/projects/9402)
[![License](https://img.shields.io/badge/License-Apache%202.0%20WITH%20LLVM--exception-blue.svg)](https://opensource.org/licenses/Apache-2.0)
[![Discord](https://img.shields.io/discord/1286067628456284244?label=Discord)](https://discord.gg/p3mVxAbdmc)

CCMath is a header-only <code>&lt;cmath&gt;</code>-style library for C++17 and later. The same functions work in constant expressions and at runtime.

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

Add CCMath’s [include directory](include) to your header search path, or use CMake to fetch the library. Set CCMATH_REVISION to the release tag or commit you want to build.

```cmake
include(FetchContent)
FetchContent_Declare(
    ccmath
    GIT_REPOSITORY https://github.com/Rinzii/ccmath.git
    GIT_TAG ${CCMATH_REVISION}
)
FetchContent_MakeAvailable(ccmath)

target_link_libraries(main PRIVATE ccmath::ccmath)
```

For [Meson](meson.build) or [Premake](premake5.lua), see the consumer examples in the build files. Use CMake to build CCMath’s own tests and tools.

## Minimum compiler versions

CCMath requires C++17 or later and `__builtin_bit_cast` in constant expressions.

| Compiler       | Minimum version                |
|----------------|--------------------------------|
| GCC            | 11.1.0                         |
| Clang          | 9.0.0                          |
| Apple Clang    | 21.0.0\*                       |
| MSVC           | 19.27 (x64)                    |
| AMD AOCC       | 3.2.0                          |
| Intel DPC++    | 2021.1.2                       |
| NVIDIA HPC SDK | 22.7                           |
| EDG            | 6.5 (GNU compatibility mode)   |

\* Lowest compiler tested

## Accuracy and conformance

CCMath aims for correct rounding in all four IEEE 754 rounding modes and follows the C and C++ rules for special values, domain errors, and range errors.

| Status                       | What it means                                                                      |
|------------------------------|------------------------------------------------------------------------------------|
| Correctly rounded, all modes | Bit-exact under all four IEEE-754 rounding modes                                   |
| Correctly rounded, nearest   | Bit-exact under round-to-nearest ties-to-even, other modes not yet covered         |
| Bounded error                | Within a documented bound of no more than 4 ULP until correct rounding is finished |

See [implementation progress](docs/STATUS.md), [rounding-mode coverage](docs/ROUNDING_STATUS.md), and [ULP bounds and measurements](docs/ULP_STATUS.md) by function.

## Validation

The [test guide](tests/README.md) covers unit tests and rigorous oracle comparisons. The [benchmarks](benchmarks) compare runtime performance with the platform libm. See the [CI workflows](.github/workflows) for tested platforms and compilers.

## Contributing

Start with the [project layout and build instructions](CONTRIBUTING.md#project-layout) or the [guide to implementing a math function](docs/approximating_functions/APPROXIMATING_FUNCTIONS.pdf). Use [GitHub Issues](https://github.com/Rinzii/ccmath/issues) for bugs and design questions and the [security policy](SECURITY.md) for private reports. Contributors follow the [code of conduct](CODE_OF_CONDUCT.md).

## License

[Apache License v2.0 with LLVM Exceptions](LICENSE).

## Acknowledgments

Algorithm and validation ideas draw on LLVM-libc, GCC libm, CORE-MATH, glibc math, and OpenLibm.
