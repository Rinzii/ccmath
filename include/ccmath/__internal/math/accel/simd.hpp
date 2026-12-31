#pragma once

#include "../../config/abi.hpp"
#include "../../config/arch/check_simd_support.hpp"
#include "../../cpp/type_traits.hpp"
#include "simd/pack.hpp"
#include "simd/scalar.hpp"

#ifdef CCMATH_HAS_SIMD_NEON64
	#include "simd/neon.hpp"
#endif

#ifdef CCMATH_HAS_SIMD_SSE2
	#include "simd/sse2.hpp"
#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template <class T>
#if defined(CCMATH_HAS_SIMD_SSE2)
		using NativePack = Pack<cpp::conditional_t<cpp::is_same_v<T, float> || cpp::is_same_v<T, double>, Sse2<T>, Scalar<T>>>;
#elif defined(CCMATH_HAS_SIMD_NEON64)
		using NativePack = Pack<cpp::conditional_t<cpp::is_same_v<T, float> || cpp::is_same_v<T, double>, Neon<T>, Scalar<T>>>;
#else
		using NativePack = Pack<Scalar<T>>;
#endif
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE
