#pragma once

#include "../../../config/arch/check_simd_support.hpp"
#include "../../../config/arch/cpu_features.hpp"
#include "../../../support/is_constant_evaluated.hpp"

#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
	#include "../../../predef/attributes/never_inline.hpp"

	#include <immintrin.h>
#elif defined(CCMATH_HAS_SIMD_SSE2)
	#include <emmintrin.h>
#endif

#include <cstddef>

namespace ccm::_internal::simd
{
#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
	[[nodiscard]]
	#ifndef CCMATH_HAS_SIMD_AVX2
	CCM_X86_TARGET("avx2") CCM_NEVER_INLINE
	#endif
		inline bool all_zero_avx2(const void * words) noexcept
	{
		const auto bits = _mm256_loadu_si256(static_cast<const __m256i *>(words));
		return _mm256_testz_si256(bits, bits) != 0;
	}
#endif

	template <typename Word, std::size_t Count>
	[[nodiscard]] constexpr bool all_zero(const Word (&words)[Count]) noexcept
	{
#ifdef CCMATH_HAS_SIMD_SSE2
		if constexpr (sizeof(words) == 32)
		{
			if (!support::is_constant_evaluated())
			{
	#ifdef CCMATH_HAS_SIMD_AVX2
				return all_zero_avx2(words);
	#else
		#ifdef CCMATH_RUNTIME_X86
				if (cpu_features().avx2)
					return all_zero_avx2(words);
		#endif
				const auto * p	 = reinterpret_cast<const unsigned char *>(words);
				const auto low	 = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
				const auto high	 = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p + 16));
				const auto empty = _mm_cmpeq_epi8(_mm_or_si128(low, high), _mm_setzero_si128());
				return _mm_movemask_epi8(empty) == 0xffff;
	#endif
			}
		}
#endif

		for (const auto word : words)
			if (word != 0)
				return false;

		return true;
	}
} // namespace ccm::_internal::simd
