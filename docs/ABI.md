# ABI compatibility

CCMath guarantees ABI stability for the public [headers](../include/ccmath).
Check <code>ccm::abi_version</code> after including the umbrella header, or use
<code>CCMATH_ABI_VERSION</code> from [version.hpp](../include/ccmath/version.hpp).

> [!IMPORTANT]
> Rebuild all consumers once when moving from unversioned CCMath to ABI 1.

## What stays stable

Within an ABI version, existing symbols keep their calling conventions, parameter and return types.
Public types keep their layout and enum values. Inline variables keep their identity.
Symbol names encode the ABI version, build options and target features.

Use a compatible compiler and target ABI. Build each program with one set of headers and the same
CCMath options, floating-point flags and [CPU target](CPU_TARGETS.md) across translation units.

## Configuration names

For example, a C++17 build for x86-64 with SSE2, 64 bits of long double precision and math errno
can put public declarations in <code>ccm::abi_v1::cfg_p64_sse2</code>.
Defining CCM_CONFIG_DISABLE_ERRNO adds <code>_noerrno</code>. Defining it as 0 also enables it.
To turn it off, leave it undefined. Set all options before including any CCMath header.

An option can change a public type or the overloads available to a caller.
It can also leave the signature alone and change an inline definition.
For example, two definitions of the same function can disagree about whether to write errno.
The [one-definition rule](https://wg21.link/basic.def.odr) matters in both cases.
We give these configurations different names so the linker can keep their definitions separate.

Matching names don't check the compiler, language mode, system headers or every floating-point flag.
Keep those consistent across translation units too.
CCM_CONFIG_HOSTED only overrides freestanding detection. The resulting freestanding setting is what matters.
We retain existing tags such as <code>_sse42</code> even when a kernel doesn't use that feature.

## Checking a build

The CMake, Meson, Bazel, Premake, and MSBuild files set CCMATH_CONFIGURED.
The headers check each option against the corresponding CCMATH_TARGET_ definition.
They also check SSE2 and AVX2 when the build supplies a target for either one.
Set options through the build system when using these files.

On Windows, MSVC and clang-cl emit [detect_mismatch](https://learn.microsoft.com/en-us/cpp/preprocessor/detect-mismatch)
records for CCMath.ABI and CCMath.configuration. The linker checks the objects in that link.

On ELF and Mach-O, a call that takes a CCMath enum can fail to link because the parameter type
includes the configuration name. Two files that only call inline functions on doubles can still link.
To check those files too, define CCMATH_EXPECTED_CONFIG_NAMESPACE for every translation unit.
Give it the same unquoted identifier from a known build of that target. With GCC or Clang, use
the same options as your program to read the identifier.

```sh
printf '#include <ccmath/ccmath.hpp>\nCCMATH_CONFIG_NAMESPACE\n' | c++ -std=c++17 -Iinclude -E -P -x c++ - | tail -1
```

For the x86-64 example, pass <code>-DCCMATH_EXPECTED_CONFIG_NAMESPACE=cfg_p64_sse2</code>.
The compiler reports both names on a mismatch. This check needs no link helper or runtime code.
It covers only files compiled with the definition. It can't check an existing library or another link.

## Rebuilding an earlier ABI 1 build

ABI 1 keeps the tags and ordering of all 13 original build options.
Rebuild all translation units together if you used the following settings with earlier release candidate headers.
These cases previously shared names with different inline definitions.

- Setting CCM_CONSTEXPR_ROUNDING_MODE to FE_UPWARD, FE_DOWNWARD or FE_TOWARDZERO adds
  <code>_rup</code>, <code>_rdown</code> or <code>_rzero</code>, respectively.
  FE_TONEAREST keeps the default name. The CCM_FE_ equivalents select the same modes.
  The preprocessor must be able to evaluate the setting. Use a single mode name without parentheses
  when host fenv is unavailable.
- The active errno, exception and nearest-only bits of CCM_MATH have tags when the corresponding
  build options haven't already selected them. Disabling exception reporting alone still allows runtime rounding queries.
- CCM_CONFIG_NO_FORCED_INLINE has its own tag. CCM_CONFIG_FORCE_FENV_H adds a tag when fenv is enabled.
- Forcing SSE2, AVX2, FMA or NEON support adds a tag if the compiler doesn't advertise the feature.
  A compiler evaluation method of -1 now uses the extended evaluation tag, matching CCMath's type selection.

## When the ABI changes

The ABI version changes only when an existing binary interface cannot be preserved.
New functions, numerical fixes, replacement kernels and new CPU backends normally keep the same ABI.

## What's excluded

Private headers, implementation namespaces and everything outside the public headers have no ABI guarantee.
This includes [C++20 modules](MODULES.md). Rebuild the modules and their importers together when updating CCMath.
