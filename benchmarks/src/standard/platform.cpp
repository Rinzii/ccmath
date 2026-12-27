#include "fp_constants.hpp"

#ifdef CCM_BENCH_SUITE
	#include <ccmath/__internal/math/accel/simd.hpp>
#endif

#include <cfloat>
#include <iostream>

int main()
{
	std::cout << "{\"ld_digits\":" << LDBL_MANT_DIG << ",\"ld_width\":" << sizeof(long double) << ",\"long_width\":" << sizeof(long);
	ccm::bench::standard::write_fp_constants(std::cout);
#if defined(CCM_BENCH_SUITE) && (defined(CCMATH_HAS_SIMD_NEON64) || defined(CCMATH_HAS_SIMD_SSE2))
	using FloatPack	 = ccm::_internal::simd::NativePack<float>;
	using DoublePack = ccm::_internal::simd::NativePack<double>;
	#ifdef CCMATH_HAS_SIMD_NEON64
	constexpr auto backend = "NEON";
	#else
	constexpr auto backend = "SSE2";
	#endif

	std::cout << ",\"simd\":{\"backend\":\"" << backend << "\",\"f32\":" << FloatPack::lanes << ",\"f64\":" << DoublePack::lanes
			  << ",\"fma\":" << std::boolalpha << (FloatPack::has_fma && DoublePack::has_fma) << '}';
#endif

	std::cout << '}';
}
