#pragma once

#include "../../../config/abi.hpp"
#include "../../../config/arch/check_simd_support.hpp"
#include "../../../config/arch/targets/x86.hpp"
#include "../../../config/compiler/msvc.hpp"
#include "../../../predef/attributes/constinit.hpp" // IWYU pragma: keep

#ifdef CCMATH_HAS_SIMD_SSE4_1
	#include <smmintrin.h>
	#define CCMATH_HAS_ROUNDING_PROBE 1
#elif defined(CCMATH_HAS_SIMD_NEON64)
	#if defined(CCMATH_COMPILER_MSVC)
		#include <arm64_neon.h>
	#else
		#include <arm_neon.h>
	#endif
	#define CCMATH_HAS_ROUNDING_PROBE 1
#endif

#ifdef CCMATH_HAS_ROUNDING_PROBE
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		[[nodiscard]] inline auto rounded_probe() noexcept
		{
	#if defined(CCMATH_COMPILER_MSVC) || defined(__AARCH64EB__)
			static CCM_CONSTINIT const volatile float magnitude = 0.75F;
			const float positive								= magnitude;
		#ifdef CCMATH_HAS_SIMD_SSE4_1
			const auto inputs = _mm_setr_ps(positive, -positive, 0.0F, 0.0F);
		#else
			const auto inputs = vset_lane_f32(-positive, vdup_n_f32(positive), 1);
		#endif
	#elif defined(CCMATH_HAS_SIMD_SSE4_1)
			static CCM_CONSTINIT const volatile __m128 inputs{0.75F, -0.75F, 0.0F, 0.0F};
	#else
			static CCM_CONSTINIT const volatile float32x2_t inputs{0.75F, -0.75F};
	#endif

	#ifdef CCMATH_HAS_SIMD_SSE4_1
			return _mm_round_ps(inputs, _MM_FROUND_CUR_DIRECTION | _MM_FROUND_NO_EXC);
	#else
			return vrndi_f32(inputs);
	#endif
		}

		[[nodiscard]] inline unsigned rounding_zero_mask() noexcept
		{
	#ifdef CCMATH_HAS_SIMD_SSE4_1
			const int zeros = _mm_movemask_ps(_mm_cmpeq_ps(rounded_probe(), _mm_setzero_ps()));
			return static_cast<unsigned>(zeros) & 3U;
	#else
			const auto zeros = vceqz_f32(rounded_probe());
			return (vget_lane_u32(zeros, 0) & 1U) | (vget_lane_u32(zeros, 1) & 2U);
	#endif
		}

		[[nodiscard]] inline bool rounds_to_nearest() noexcept
		{
	#ifdef CCMATH_HAS_SIMD_SSE4_1
			const auto ones = _mm_castps_si128(_mm_setr_ps(1.0F, 1.0F, 0.0F, 0.0F));
			return _mm_testc_si128(_mm_castps_si128(rounded_probe()), ones) != 0;
	#else
			const auto zeros = vceqz_f32(rounded_probe());
			return vget_lane_u64(vreinterpret_u64_u32(zeros), 0) == 0;
	#endif
		}
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE
#endif
