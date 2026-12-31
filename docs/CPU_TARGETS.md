# CPU targets

On x86 and x86-64, CCMath's build files default to AVX2 when the compiler accepts the flag.
If you include the headers directly, your compiler flags determine which instructions CCMath can use.

If you need to support older x86 processors, select SSE2 or enable runtime detection.
On x86, runtime detection builds for SSE2 and checks which instructions the CPU and operating system support on first use.
Keep the same settings across translation units. Compiling your entire program with AVX2 would allow the compiler to use those instructions before the check.

On ARM64, runtime detection checks for NEON on first use. If the operating system cannot confirm support, CCMath uses its generic implementations.
Your compiler can still emit instructions enabled by the target flags.

| Build system | SSE2 on x86                      | Runtime detection                                 |
| ------------ | -------------------------------- | ------------------------------------------------- |
| CMake        | -DCCMATH_SIMD_PREFER=SSE2        | -DCCMATH_ENABLE_RUNTIME_CPU_DETECTION=ON          |
| MSBuild      | CCMATH_SIMD_PREFER=SSE2          | CCMATH_ENABLE_RUNTIME_CPU_DETECTION=true          |
| Meson        | -Dsimd_prefer=sse2               | -Denable_runtime_cpu_detection=true               |
| Premake      | --ccmath-simd-prefer=sse2        | --ccmath-enable-runtime-cpu-detection=true        |
| Bazel        | --define ccmath_simd_prefer=sse2 | --define ccmath_enable_runtime_cpu_detection=true |

In CMake, set these options before calling add_subdirectory or find_package.
If you include the headers directly, define CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION. On x86, also target SSE2.
On 32-bit x86 with GCC, also pass -mfpmath=sse. An x87 load can quiet a signaling NaN before we check its bits.

## Disabling SIMD

CCMATH_DISABLE_RUNTIME_SIMD disables packed operations such as [square root for arrays](../include/ccmath/ext/batch.hpp).
A scalar call to ccm::sqrt can still use the hardware square root instruction.
To disable native fused multiply-add, set CCMATH_DISABLE_RUNTIME_BUILTIN_FMA and turn off contraction in your compiler.
