#pragma once

#include "../../config/arch/check_simd_support.hpp"
#include "simd/pack.hpp"
#include "simd/scalar.hpp"

#ifdef CCMATH_HAS_SIMD_NEON64
	#include "simd/neon.hpp"
#endif

#ifdef CCMATH_HAS_SIMD_SSE2
	#include "simd/sse2.hpp"
#endif

#include <type_traits>

namespace ccm::_internal::simd
{
	template <class T>
#if defined(CCMATH_HAS_SIMD_SSE2)
	using NativePack = Pack<std::conditional_t<std::is_same_v<T, float> || std::is_same_v<T, double>, Sse2<T>, Scalar<T>>>;
#elif defined(CCMATH_HAS_SIMD_NEON64)
	using NativePack = Pack<std::conditional_t<std::is_same_v<T, float> || std::is_same_v<T, double>, Neon<T>, Scalar<T>>>;
#else
	using NativePack = Pack<Scalar<T>>;
#endif
} // namespace ccm::_internal::simd
