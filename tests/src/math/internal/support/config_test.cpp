/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/config/arch/check_arch_support.hpp"
#include "ccmath/__internal/config/compiler.hpp"
#include "ccmath/__internal/config/platform/check_platform_support.hpp"

#if defined(CCM_TARGET_ARCH_ARM) + defined(CCM_TARGET_ARCH_X86) + defined(CCM_TARGET_ARCH_WASM) > 1
	#error "Overlapping target architectures"
#endif

#if defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC) || defined(__arm64ec__)
static_assert(CCM_TARGET_ARCH_ARM && CCM_TARGET_ARCH_ARM64 == CCM_TARGET_ARCH_AARCH64);
#elif defined(__arm__) || defined(_M_ARM)
static_assert(CCM_TARGET_ARCH_ARM && CCM_TARGET_ARCH_ARM32 == CCM_TARGET_ARCH_AARCH32);
#elif defined(__x86_64__) || defined(_M_X64)
static_assert(CCM_TARGET_ARCH_X86 && CCM_TARGET_ARCH_X86_64 && CCMATH_TARGET_ARCH_X64);
#elif defined(__i386__) || defined(_M_IX86)
static_assert(CCM_TARGET_ARCH_X86 && CCM_TARGET_ARCH_X86_32 && CCMATH_TARGET_ARCH_X86);
#elif defined(__wasm32__)
static_assert(CCM_TARGET_ARCH_WASM && CCM_TARGET_ARCH_WASM32);
#elif defined(__wasm64__)
static_assert(CCM_TARGET_ARCH_WASM && CCM_TARGET_ARCH_WASM64);
#elif defined(__riscv) && __riscv_xlen == 64
static_assert(CCM_TARGET_ARCH_RISCV64);
#elif defined(__s390x__)
static_assert(CCM_TARGET_ARCH_S390X);
#elif defined(__powerpc64__)
static_assert(CCM_TARGET_ARCH_PPC64);
#endif

#if defined(__EMSCRIPTEN__)
static_assert(CCM_TARGET_PLATFORM_EMSCRIPTEN);
static_assert(ccm::_internal::platform::native_compiler<ccm::_internal::platform::compiler::eEmscripten>::value);
#elif defined(__wasi__)
static_assert(CCM_TARGET_PLATFORM_WASI);
#elif defined(__ANDROID__)
static_assert(CCM_TARGET_PLATFORM_ANDROID && CCM_TARGET_PLATFORM_MOBILE);
#elif defined(__linux__)
static_assert(CCM_TARGET_PLATFORM_LINUX);
#elif defined(__FreeBSD__)
static_assert(CCM_TARGET_PLATFORM_BSD && CCM_TARGET_PLATFORM_FREEBSD);
#elif defined(__NetBSD__)
static_assert(CCM_TARGET_PLATFORM_BSD && CCM_TARGET_PLATFORM_NETBSD);
#elif defined(__OpenBSD__)
static_assert(CCM_TARGET_PLATFORM_BSD && CCM_TARGET_PLATFORM_OPENBSD);
#elif defined(_WIN32)
static_assert(CCM_TARGET_PLATFORM_WINDOWS);
#elif defined(__APPLE__)
static_assert(CCM_TARGET_PLATFORM_APPLE);
#endif
