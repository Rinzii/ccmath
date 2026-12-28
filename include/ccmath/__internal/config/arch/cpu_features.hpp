/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../support/is_constant_evaluated.hpp"
#include "check_scalar_support.hpp"
#include "targets/x86.hpp"

#if defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION) && defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCM_TARGET_ARCH_X86) &&                                     \
	(defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__))
	#define CCMATH_RUNTIME_X86 1
	#include "../../predef/attributes/never_inline.hpp"
	#if defined(_MSC_VER)
// Only these two intrinsics are needed from <intrin.h>.
extern "C" void __cdecl __cpuidex(int[4], int, int);
extern "C" unsigned __int64 __cdecl _xgetbv(unsigned int);
		#if !defined(__clang__)
			#pragma intrinsic(__cpuidex, _xgetbv)
		#endif
	#else
		#include <cpuid.h>
	#endif
#elif defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION) && defined(CCMATH_HAS_SCALAR_NEON64)
	#define CCMATH_RUNTIME_ARM64 1
	#include "../../predef/attributes/never_inline.hpp"
	#if defined(__linux__) && __has_include(<sys/auxv.h>) && __has_include(<asm/hwcap.h>)
		#include <asm/hwcap.h>
		#include <sys/auxv.h>

		#include <cerrno>
	#elif defined(__FreeBSD__)
		#include <sys/auxv.h>
	#elif defined(__APPLE__)
		#include <sys/sysctl.h>

		#include <cerrno>
	#elif defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall IsProcessorFeaturePresent(unsigned long);
	#endif
#endif

#if defined(CCMATH_RUNTIME_X86) || defined(CCMATH_RUNTIME_ARM64)
/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{
	#ifdef CCMATH_RUNTIME_X86
	struct CpuFeatures
	{
		bool sse2;
		bool sse41;
		bool avx;
		bool avx2;
		bool fma;
	};
	#else
	struct CpuFeatures
	{
		bool neon;
	};
	#endif

	namespace cpu_detail
	{
	#ifdef CCMATH_RUNTIME_X86
		inline constexpr unsigned avx_state = (1u << 27) | (1u << 28); // OSXSAVE and AVX

		constexpr CpuFeatures decode(unsigned ecx, unsigned edx, unsigned ebx7, unsigned xcr0) noexcept
		{
			const bool avx = (ecx & avx_state) == avx_state && (xcr0 & 6) == 6;
			return {(edx & (1u << 26)) != 0, (ecx & (1u << 19)) != 0, avx, avx && (ebx7 & (1u << 5)) != 0, avx && (ecx & (1u << 12)) != 0};
		}

		template <unsigned Register>
		#ifdef CCMATH_X86_MODULE
		unsigned read_xcr() noexcept;
		#else
			#if defined(__clang__) || defined(__GNUC__)
		__attribute__((target("xsave")))
			#endif
		unsigned read_xcr() noexcept
		{
			#if defined(_MSC_VER)
			return static_cast<unsigned>(_xgetbv(Register));
			#else
			return static_cast<unsigned>(__builtin_ia32_xgetbv(Register));
			#endif
		}
		#endif

		CCM_NEVER_INLINE inline CpuFeatures detect() noexcept
		{
			unsigned ecx, edx, ebx7 = 0;
		#if defined(_MSC_VER)
			int regs[4]{};
			__cpuidex(regs, 0, 0);
			const int last = regs[0];
			__cpuidex(regs, 1, 0);
			ecx = static_cast<unsigned>(regs[2]);
			edx = static_cast<unsigned>(regs[3]);
			if (last >= 7)
			{
				__cpuidex(regs, 7, 0);
				ebx7 = static_cast<unsigned>(regs[1]);
			}
		#else
			unsigned last, eax, ebx;
			__cpuid_count(0, 0, last, ebx, ecx, edx);
			__cpuid_count(1, 0, eax, ebx, ecx, edx);
			if (last >= 7)
			{
				unsigned c, d;
				__cpuid_count(7, 0, eax, ebx7, c, d);
			}
		#endif
			const unsigned xcr0 = (ecx & avx_state) == avx_state ? read_xcr<0>() : 0u;
			return decode(ecx, edx, ebx7, xcr0);
		}
	#else
		CCM_NEVER_INLINE inline CpuFeatures detect() noexcept
		{
		#if defined(__linux__) && defined(AT_HWCAP) && defined(HWCAP_ASIMD)
			const int saved_errno = errno;
			const auto caps		  = getauxval(AT_HWCAP);
			errno				  = saved_errno;
			return {(caps & HWCAP_ASIMD) != 0};
		#elif defined(__FreeBSD__)
			unsigned long caps{};
			return {elf_aux_info(AT_HWCAP, &caps, sizeof(caps)) == 0 && (caps & HWCAP_ASIMD) != 0};
		#elif defined(__APPLE__)
			const int saved_errno = errno;
			int neon{};
			auto size		 = sizeof(neon);
			const int status = sysctlbyname("hw.optional.neon", &neon, &size, nullptr, 0);
			errno			 = saved_errno;
			return {status == 0 && neon != 0};
		#elif defined(_WIN32)
			constexpr unsigned long arm_neon_instructions_available = 19;
			return {IsProcessorFeaturePresent(arm_neon_instructions_available) != 0};
		#else
			return {false};
		#endif
		}
	#endif
	} // namespace cpu_detail

	[[nodiscard]] inline const CpuFeatures & cpu_features() noexcept
	{
		static const CpuFeatures features = cpu_detail::detect();
		return features;
	}
} // namespace ccm::_internal

/// \endcond
#endif

namespace ccm::_internal::rt
{
	[[nodiscard]] constexpr bool use_native_math() noexcept
	{
#ifdef CCMATH_RUNTIME_ARM64
		return !support::is_constant_evaluated() && cpu_features().neon;
#else
		return !support::is_constant_evaluated();
#endif
	}
} // namespace ccm::_internal::rt

// Limit optional x86 instructions to the functions selected at runtime.
#if defined(CCMATH_RUNTIME_X86) && (defined(__GNUC__) || defined(__clang__))
	#define CCM_X86_TARGET(features) __attribute__((target(features)))
#else
	#define CCM_X86_TARGET(features)
#endif
