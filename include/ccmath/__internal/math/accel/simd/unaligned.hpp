#pragma once

#include "../../../config/abi.hpp"
#include "../../../config/arch/check_simd_support.hpp"

#ifdef CCMATH_HAS_SIMD_SSE2
	#include "../../../cpp/cstring.hpp"
	#include "../../../predef/attributes/always_inline.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template <typename Vector>
		CCM_ALWAYS_INLINE void load_unaligned(Vector & value, const void * source) noexcept
		{
			cpp::memcpy(&value, source, sizeof(value));
		}

		template <typename Vector>
		CCM_ALWAYS_INLINE void store_unaligned(void * destination, const Vector & value) noexcept
		{
			cpp::memcpy(destination, &value, sizeof(value));
		}
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE
#endif
