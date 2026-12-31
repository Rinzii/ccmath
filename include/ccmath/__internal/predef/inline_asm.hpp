#pragma once

#include "../config/arch/targets/x86.hpp"
#include "../config/compiler/nvidia_hpc.hpp"

#if defined(CCM_CONFIG_DISABLE_INLINE_ASM) || defined(_MSC_VER)
	#undef CCM_INLINE_ASM
	#undef CCM_ASM_FP_REGISTER
#elif !defined(CCM_INLINE_ASM) && (defined(__GNUC__) || defined(__clang__))
	#define CCM_INLINE_ASM __asm__ __volatile__
#endif

#ifdef CCM_INLINE_ASM
	#if defined(CCM_TARGET_ARCH_X86) && !defined(__SOFTFP__) && !defined(CCMATH_COMPILER_NVIDIA_HPC)
		#define CCM_HAS_X87_ASM 1
	#endif

	#ifdef __SSE2__
		#define CCM_ASM_FP_REGISTER(value) "+x"(value)
	#elif defined(__aarch64__) && defined(__ARM_NEON)
		#define CCM_ASM_FP_REGISTER(value) "+w"(value)
	#endif
#endif
