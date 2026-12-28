#pragma once

#include "../../../config/arch/check_simd_support.hpp"

#ifdef CCMATH_HAS_SIMD_SSE2
	#include "../../../predef/attributes/always_inline.hpp"

	#include <cstring>

namespace ccm::_internal::simd
{
	template <typename Vector>
	CCM_ALWAYS_INLINE void load_unaligned(Vector & value, const void * source) noexcept
	{
		std::memcpy(&value, source, sizeof(value));
	}

	template <typename Vector>
	CCM_ALWAYS_INLINE void store_unaligned(void * destination, const Vector & value) noexcept
	{
		std::memcpy(destination, &value, sizeof(value));
	}
} // namespace ccm::_internal::simd
#endif
