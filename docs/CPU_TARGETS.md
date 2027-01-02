# CPU targets

CCMath inherits your compiler's CPU target by default.
Select AVX2 only if every machine that runs the program supports it.
The flag can affect every C++ source file in the target, including files that do not include CCMath.

On x86, runtime detection takes precedence over the AVX2 option.
It uses an SSE2 baseline and checks which instructions the CPU and operating system support on first use.
Keep the same settings across translation units. Compiling your entire program with AVX2 would allow the compiler to use those instructions before the check.

On ARM64, runtime detection checks for NEON on first use. If the operating system cannot confirm support, CCMath uses its generic implementations.
Your compiler can still emit instructions enabled by the target flags.

| Build system | AVX2 on x86                      | SSE2 on x86                      | Runtime detection                                 |
| ------------ | -------------------------------- | -------------------------------- | ------------------------------------------------- |
| CMake        | -DCCMATH_SIMD_PREFER=AVX2        | -DCCMATH_SIMD_PREFER=SSE2        | -DCCMATH_ENABLE_RUNTIME_CPU_DETECTION=ON          |
| MSBuild      | CCMATH_SIMD_PREFER=AVX2          | CCMATH_SIMD_PREFER=SSE2          | CCMATH_ENABLE_RUNTIME_CPU_DETECTION=true          |
| Meson        | -Dccmath:simd_prefer=avx2        | -Dccmath:simd_prefer=sse2        | -Dccmath:enable_runtime_cpu_detection=true        |
| Premake      | --ccmath-simd-prefer=avx2        | --ccmath-simd-prefer=sse2        | --ccmath-enable-runtime-cpu-detection=true        |
| Bazel        | --define ccmath_simd_prefer=avx2 | --define ccmath_simd_prefer=sse2 | --define ccmath_enable_runtime_cpu_detection=true |

In CMake, set these options before calling add_subdirectory or find_package.
For runtime detection with direct header use, define CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION. On x86, also target SSE2.
On 32-bit x86 with GCC, select SSE2 or pass -msse2 -mfpmath=sse yourself. An x87 load can quiet a signaling NaN before CCMath checks its bits.

## Disabling SIMD

CCMATH_DISABLE_RUNTIME_SIMD disables packed operations such as [square root for arrays](../include/ccmath/ext/batch.hpp).
A scalar call to ccm::sqrt can still use the hardware square root instruction.
To disable native fused multiply-add, set CCMATH_DISABLE_RUNTIME_BUILTIN_FMA and turn off contraction in your compiler.
