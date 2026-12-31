/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../../config/abi.hpp"
#include "../../../config/arch/check_scalar_support.hpp"
#include "../../../config/arch/cpu_features.hpp"
#include "../../../cpp/type_traits.hpp"
#include "../../../predef/attributes/never_inline.hpp"

#ifdef CCMATH_HAS_SCALAR_SSE2

	#include "../../../predef/unlikely.hpp"
	#include "../../../support/fenv/host_fenv.hpp"
	#include "../../../support/fp/fp_bits.hpp"

	#include <emmintrin.h>

	#if defined(CCMATH_RUNTIME_X86)
		#if !defined(CCMATH_HAS_SCALAR_SSE4_1)
			#define CCMATH_RUNTIME_SSE41 1
		#endif
		#if !defined(CCMATH_HAS_SCALAR_FMA3) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA) && defined(CCM_CONFIG_HAS_FENV)
			#define CCMATH_RUNTIME_FMA 1
		#endif
	#endif

	#if defined(CCMATH_HAS_SCALAR_FMA3) || defined(CCMATH_RUNTIME_X86)
		#include <immintrin.h>
	#elif defined(CCMATH_HAS_SCALAR_SSE4_1)
		#include <smmintrin.h>
	#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace rt
	{
		template <typename T>
		struct Sse2Math
		{
			using Bits = support::fp::FPBits<T>;

	#ifdef CCMATH_HAS_SCALAR_FMA3
			static constexpr bool has_fma = true;
	#else
			static constexpr bool has_fma = false;
	#endif
			static constexpr bool available = true;
	#if defined(CCMATH_HAS_SCALAR_SSE4_1) || defined(CCMATH_RUNTIME_SSE41)
			static constexpr bool use_rounding_intrinsics = true;
	#else
			static constexpr bool use_rounding_intrinsics = false;
	#endif

	#ifdef CCMATH_HAS_SCALAR_SSE4_1
			static constexpr bool has_native_rounding = true;
	#else
			static constexpr bool has_native_rounding = false;
	#endif

	#if defined(CCMATH_HAS_SCALAR_FMA3) || defined(CCMATH_RUNTIME_FMA)
			[[nodiscard]] static T fmadd(T x, T y, T z) noexcept;
	#endif

			[[nodiscard]] static T positive_difference(T x, T y) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					const auto rhs	= _mm_set_ss(y);
					const auto diff = _mm_sub_ss(_mm_max_ss(_mm_set_ss(x), rhs), rhs);
					return _mm_cvtss_f32(_mm_andnot_ps(_mm_set_ss(-0.0F), diff));
				}
				else
				{
					const auto rhs	= _mm_set_sd(y);
					const auto diff = _mm_sub_sd(_mm_max_sd(_mm_set_sd(x), rhs), rhs);
					return _mm_cvtsd_f64(_mm_andnot_pd(_mm_set_sd(-0.0), diff));
				}
			}

			template <int Shift>
			[[nodiscard]] static T add_bits(T x, int increment) noexcept
			{
				const auto offset = _mm_slli_epi64(_mm_set_epi64x(0, increment), Shift);
				if constexpr (cpp::is_same_v<T, float>)
				{
					const auto sum = _mm_add_epi64(_mm_castps_si128(_mm_set_ss(x)), offset);
					return _mm_cvtss_f32(_mm_castsi128_ps(sum));
				}
				else
				{
					const auto sum = _mm_add_epi64(_mm_castpd_si128(_mm_set_sd(x)), offset);
					return _mm_cvtsd_f64(_mm_castsi128_pd(sum));
				}
			}

			// UCOMI raises invalid for signaling NaNs even when the caller discards the root.
			[[nodiscard]] static bool below_min_normal(T num) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_ucomigt_ss(_mm_set_ss(0x1p-126f), _mm_load_ss(&num)) != 0; // Smallest normal binary32.
				}
				else
				{
					return _mm_ucomigt_sd(_mm_set_sd(0x1p-1022), _mm_load_sd(&num)) != 0; // Smallest normal binary64.
				}
			}

			// Subtracting 1 from the normalized fraction is exact even with DAZ enabled. Rescaling the root only changes its exponent.
			[[nodiscard]] static T sqrt_subnormal(T num) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					const auto one	= _mm_set_ss(1.0f);
					const auto z	= _mm_sub_ss(_mm_or_ps(_mm_load_ss(&num), one), one);
					const auto root = _mm_castps_si128(_mm_sqrt_ss(z));
					return _mm_cvtss_f32(_mm_castsi128_ps(_mm_sub_epi32(root, _mm_set1_epi32(63 << 23)))); // Scale the root by 2^-63.
				}
				else
				{
					const auto one	= _mm_set_sd(1.0);
					const auto z	= _mm_sub_sd(_mm_or_pd(_mm_load_sd(&num), one), one);
					const auto root = _mm_castpd_si128(_mm_sqrt_sd(z, z));
					return _mm_cvtsd_f64(_mm_castsi128_pd(_mm_sub_epi64(root, _mm_set1_epi64x(511LL << 52)))); // Scale the root by 2^-511.
				}
			}

			[[nodiscard]] static T sqrt(T num) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_cvtss_f32(_mm_sqrt_ss(_mm_load_ss(&num)));
				}
				else
				{
					const auto value = _mm_load_sd(&num);
					return _mm_cvtsd_f64(_mm_sqrt_sd(value, value));
				}
			}

	#if defined(CCMATH_HAS_SCALAR_SSE4_1) || defined(CCMATH_RUNTIME_SSE41)
			[[nodiscard]] static T ceil(T num) noexcept
			{
				return round_sse41<_MM_FROUND_TO_POS_INF | _MM_FROUND_NO_EXC>(num);
			}

			[[nodiscard]] static T floor(T num) noexcept
			{
				return round_sse41<_MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC>(num);
			}

			[[nodiscard]] static T trunc(T num) noexcept
			{
				return round_sse41<_MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC>(num);
			}
	#endif
	#ifdef CCMATH_HAS_SCALAR_SSE4_1
			[[nodiscard]] static T roundeven(T num) noexcept
			{
				return round_sse41<_MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC>(num);
			}
	#endif

	#ifdef CCMATH_RUNTIME_SSE41
			[[nodiscard]] static bool can_round(T num) noexcept
			{
				// ROUNDSS/ROUNDSD treat denormals as zero when DAZ is set.
				return cpu_features().sse41 && !Bits(num).is_subnormal();
			}
	#endif

	#if defined(CCMATH_HAS_SCALAR_SSE4_1) || defined(CCMATH_RUNTIME_SSE41)
			[[nodiscard]] static T nearbyint(T num) noexcept
			{
				return round_sse41<_MM_FROUND_CUR_DIRECTION | _MM_FROUND_NO_EXC>(num);
			}
	#endif

			[[nodiscard]] static T rint(T num) noexcept
			{
	#ifdef CCMATH_HAS_SCALAR_SSE4_1
				return round_sse41<_MM_FROUND_CUR_DIRECTION>(num);
	#else
		#ifdef CCMATH_RUNTIME_SSE41
				if (can_round(num))
				{
					return round_sse41<_MM_FROUND_CUR_DIRECTION>(num);
				}
		#endif
				const Bits bits(num);
				if (bits.get_exponent() >= static_cast<int>(Bits::fraction_length))
				{
					return bits.is_nan() ? num + num : num;
				}

				const T offset = Bits::create_value(bits.sign(), Bits::exponent_bias + Bits::fraction_length, 0).get_val();
				if constexpr (cpp::is_same_v<T, float>)
				{
					const auto shift   = _mm_set_ss(offset);
					const auto rounded = _mm_sub_ss(_mm_add_ss(_mm_set_ss(num), shift), shift);
					return _mm_cvtss_f32(_mm_or_ps(_mm_andnot_ps(_mm_set_ss(-0.0F), rounded), _mm_and_ps(_mm_set_ss(-0.0F), shift)));
				}
				else
				{
					const auto shift   = _mm_set_sd(offset);
					const auto rounded = _mm_sub_sd(_mm_add_sd(_mm_set_sd(num), shift), shift);
					return _mm_cvtsd_f64(_mm_or_pd(_mm_andnot_pd(_mm_set_sd(-0.0), rounded), _mm_and_pd(_mm_set_sd(-0.0), shift)));
				}
	#endif
			}

		private:
	#if defined(CCMATH_HAS_SCALAR_SSE4_1) || defined(CCMATH_RUNTIME_SSE41)
			template <int Direction>
			[[nodiscard]] static T round_sse41(T num) noexcept;
	#endif
		};

	#if defined(CCMATH_HAS_SCALAR_FMA3) || (defined(CCMATH_RUNTIME_FMA) && !defined(CCMATH_X86_MODULE))
		template <typename T>
		#ifdef CCMATH_RUNTIME_FMA
		CCM_X86_TARGET("fma")
		CCM_NEVER_INLINE
		#endif
			T Sse2Math<T>::fmadd(T x, T y, T z) noexcept
		{
			if constexpr (cpp::is_same_v<T, float>)
			{
				return _mm_cvtss_f32(_mm_fmadd_ss(_mm_set_ss(x), _mm_set_ss(y), _mm_set_ss(z)));
			}
			else
			{
				return _mm_cvtsd_f64(_mm_fmadd_sd(_mm_set_sd(x), _mm_set_sd(y), _mm_set_sd(z)));
			}
		}
	#endif

	#if defined(CCMATH_HAS_SCALAR_SSE4_1) || (defined(CCMATH_RUNTIME_SSE41) && !defined(CCMATH_X86_MODULE))
		template <typename T>
		template <int Direction>
		#ifdef CCMATH_RUNTIME_SSE41
		CCM_X86_TARGET("sse4.1")
		CCM_NEVER_INLINE
		#endif
			T Sse2Math<T>::round_sse41(T num) noexcept
		{
			if constexpr (cpp::is_same_v<T, float>)
			{
				const auto value = _mm_set_ss(num);
				return _mm_cvtss_f32(_mm_round_ss(value, value, Direction));
			}
			else
			{
				const auto value = _mm_set_sd(num);
				return _mm_cvtsd_f64(_mm_round_sd(value, value, Direction));
			}
		}
	#endif
	} // namespace rt

CCM_END_INTERNAL_NAMESPACE

#endif
