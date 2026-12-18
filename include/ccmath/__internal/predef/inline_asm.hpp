#pragma once

#if defined(CCM_CONFIG_DISABLE_INLINE_ASM) || defined(_MSC_VER)
	#undef CCM_INLINE_ASM
	#undef CCM_ASM_FP_REGISTER
#elif !defined(CCM_INLINE_ASM) && (defined(__GNUC__) || defined(__clang__))
	#define CCM_INLINE_ASM __asm__ __volatile__
#endif

#ifdef CCM_INLINE_ASM
	#ifdef __SSE2__
		#define CCM_ASM_FP_REGISTER "x"
	#elif defined(__aarch64__) && defined(__ARM_NEON)
		#define CCM_ASM_FP_REGISTER "w"
	#endif
#endif
