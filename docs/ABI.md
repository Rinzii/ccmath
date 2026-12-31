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

## When the ABI changes

The ABI version changes only when an existing binary interface cannot be preserved.
New functions, numerical fixes, replacement kernels and new CPU backends normally keep the same ABI.

## What's excluded

Private headers, implementation namespaces and everything outside the public headers have no ABI guarantee.
This includes [C++20 modules](MODULES.md). Rebuild the modules and their importers together when updating CCMath.
