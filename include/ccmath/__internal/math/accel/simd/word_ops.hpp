#pragma once

#include "../../../config/abi.hpp"
#include "../../../config/arch/check_simd_support.hpp"
#include "../../../config/arch/cpu_features.hpp"
#include "../../../cpp/cstdint.hpp"
#include "../../../support/is_constant_evaluated.hpp"
#include "unaligned.hpp"

#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
	#include "../../../predef/attributes/never_inline.hpp"

	#include <immintrin.h>
#elif defined(CCMATH_HAS_SIMD_SSE2)
	#include <emmintrin.h>
#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
		template <cpp::size_t Bytes>
	#ifdef CCMATH_X86_MODULE
		[[nodiscard]] bool all_zero_avx2(const void * words) noexcept;
	#else
		[[nodiscard]]
		#ifndef CCMATH_HAS_SIMD_AVX2
		CCM_X86_TARGET("avx2") CCM_NEVER_INLINE
		#endif
			bool all_zero_avx2(const void * words) noexcept
		{
			__m256i bits;
			static_assert(Bytes == sizeof(bits));
			load_unaligned(bits, words);
			return _mm256_testz_si256(bits, bits) != 0;
		}
	#endif
#endif

		template <typename Word, cpp::size_t WordCount>
		[[nodiscard]] constexpr bool all_zero(const Word (&words)[WordCount]) noexcept
		{
#ifdef CCMATH_HAS_SIMD_SSE2
			if constexpr (sizeof(words) == 32) // One AVX2 register.
			{
				if (!support::is_constant_evaluated())
				{
	#ifdef CCMATH_HAS_SIMD_AVX2
					return all_zero_avx2<sizeof(words)>(words);
	#else
		#ifdef CCMATH_RUNTIME_X86
					if (cpu_features().avx2)
					{
						return all_zero_avx2<sizeof(words)>(words);
					}
		#endif

					__m128i halves[2]{};
					load_unaligned(halves, words);
					const auto empty = _mm_cmpeq_epi8(_mm_or_si128(halves[0], halves[1]), _mm_setzero_si128());
					return _mm_movemask_epi8(empty) == 0xffff; // All 16 bytes are zero.
	#endif
				}
			}
#endif

			for (cpp::size_t i = 0; i < WordCount; ++i)
			{
				if (words[i] != 0)
				{
					return false;
				}
			}

			return true;
		}
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE
