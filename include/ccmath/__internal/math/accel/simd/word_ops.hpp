#pragma once

#include "../../../config/arch/check_simd_support.hpp" // IWYU pragma: keep

#ifdef CCMATH_HAS_SIMD_AVX2
	#include "../../../support/bit_cast.hpp"
	#include "../../../support/is_constant_evaluated.hpp"

	#include <immintrin.h>
#endif

#include <cstddef>

namespace ccm::_internal::simd
{
	template <typename Word, std::size_t Count>
	[[nodiscard]] constexpr bool all_zero(const Word (&words)[Count]) noexcept
	{
#ifdef CCMATH_HAS_SIMD_AVX2
		if constexpr (sizeof(words) == sizeof(__m256i))
		{
			if (!support::is_constant_evaluated())
			{
				const auto bits = support::bit_cast<__m256i>(words);
				return _mm256_testz_si256(bits, bits) != 0;
			}
		}
#endif

		for (const auto word : words)
		{
			if (word != 0)
			{
				return false;
			}
		}

		return true;
	}
} // namespace ccm::_internal::simd
