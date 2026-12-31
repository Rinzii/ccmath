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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/config/arch/check_simd_support.hpp"
#include "../../../__internal/config/arch/cpu_features.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/accel/simd/unaligned.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/predef/has_builtin.hpp"
#include "../../../__internal/predef/inline_asm.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "policy.hpp"

#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
	#include <immintrin.h>
#elif defined(CCMATH_HAS_SIMD_SSE2)
	#include <emmintrin.h>
#elif defined(CCMATH_HAS_SIMD_NEON64)
	#if defined(CCMATH_COMPILER_MSVC) && defined(_M_ARM64)
		#include <arm64intr.h>
		#include <intrin.h>
	#endif
	#ifdef CCMATH_COMPILER_MSVC
		#include <arm64_neon.h>
	#else
		#include <arm_neon.h>
	#endif
#endif

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
#if defined(CCMATH_HAS_SIMD_SSE2) || defined(CCMATH_HAS_SIMD_NEON64)
		// When a lane can trap, the caller must see all preceding stores.
		template <typename T>
		CCM_NEVER_INLINE void exceptional_roots(const T * x, T * out, cpp::size_t lanes) noexcept
		{
			for (cpp::size_t j = 0; j < lanes; ++j)
			{
				out[j] = sqrt_impl(x[j]);
			}
		}

	#if defined(CCMATH_HAS_SIMD_SSE2)
		// With traps masked, all negative nonzero inputs share one domain result and need only one error report.
		inline constexpr bool report_root_invalid =
			(support::fenv::ccm_math_err_handling() & support::fenv::get_mode(support::fenv::ccm_math_err_mode::eErrnoExcept)) != 0;

		// Comparing the signed negation with the fraction mask excludes -0 and NaNs. Subtract before splitting words to include the borrow.
		template <typename T>
		CCM_NEVER_INLINE cpp::size_t roots_sse2(const T * x, T * out, cpp::size_t count) noexcept
		{
			constexpr cpp::size_t lanes = 16 / sizeof(T);
			const auto zero				= _mm_setzero_si128();
			const auto fallback =
				sizeof(T) == 4 ? _mm_castps_si128(_mm_set1_ps(rt::sqrt_domain_nan<float>())) : _mm_castpd_si128(_mm_set1_pd(rt::sqrt_domain_nan<double>()));
			auto any	  = zero;
			cpp::size_t i = 0;

			for (; count - i >= lanes; i += lanes)
			{
				__m128i v;
				load_unaligned(v, x + i);

				__m128i domain;
				if constexpr (sizeof(T) == 4)
				{
					domain = _mm_cmpgt_epi32(_mm_sub_epi32(zero, v), _mm_set1_epi32(0x007fffff));
				}
				else
				{
					const auto hi = _mm_cmpgt_epi32(_mm_sub_epi64(zero, v), _mm_set1_epi32(0x000fffff));
					domain		  = _mm_shuffle_epi32(hi, _MM_SHUFFLE(3, 3, 1, 1));
				}

				any		  = _mm_or_si128(any, domain);
				auto safe = _mm_andnot_si128(domain, v);

				// Quiet signaling NaNs by hand so sqrt doesn't raise invalid when reporting is disabled.
				if constexpr (!report_root_invalid)
				{
					if constexpr (sizeof(T) == 4)
					{
						const auto abs	= _mm_and_si128(v, _mm_set1_epi32(0x7fffffff));
						const auto diff = _mm_sub_epi32(_mm_set1_epi32(0x7f800000), abs);
						safe			= _mm_or_si128(safe, _mm_and_si128(_mm_srli_epi32(diff, 9), _mm_set1_epi32(0x00400000)));
					}
					else
					{
						const auto abs	= _mm_and_si128(v, _mm_set1_epi64x(0x7fffffffffffffffLL));
						const auto diff = _mm_sub_epi64(_mm_set1_epi64x(0x7ff0000000000000LL), abs);
						safe			= _mm_or_si128(safe, _mm_and_si128(_mm_srli_epi64(diff, 12), _mm_set1_epi64x(0x0008000000000000LL)));
					}
				}

				// Mask both sides of the select because 1 - 1 can produce -0 when rounding downward.
				__m128i root;
				if constexpr (sizeof(T) == 4)
				{
					const auto tiny		= _mm_and_si128(_mm_cmpgt_epi32(v, zero), _mm_cmpgt_epi32(_mm_set1_epi32(0x00800000), v));
					const auto one		= _mm_set1_ps(1.0f);
					const auto mantissa = _mm_and_si128(v, tiny);
					const auto z		= _mm_sub_ps(_mm_or_ps(_mm_castsi128_ps(mantissa), one), one);
					const auto arg		= _mm_or_si128(_mm_and_si128(tiny, _mm_castps_si128(z)), _mm_andnot_si128(tiny, safe));
					const auto r		= _mm_castps_si128(_mm_sqrt_ps(_mm_castsi128_ps(arg)));
					root				= _mm_sub_epi32(r, _mm_and_si128(tiny, _mm_set1_epi32(63 << 23)));
				}
				else
				{
					// The negated encoding distinguishes +0 from subnormals with only the low word set.
					const auto low		= _mm_cmpeq_epi32(_mm_srli_epi32(v, 20), zero);
					const auto nonzero	= _mm_srai_epi32(_mm_sub_epi64(zero, v), 31);
					const auto tiny		= _mm_shuffle_epi32(_mm_and_si128(low, nonzero), _MM_SHUFFLE(3, 3, 1, 1));
					const auto one		= _mm_set1_pd(1.0);
					const auto mantissa = _mm_and_si128(v, tiny);
					const auto z		= _mm_sub_pd(_mm_or_pd(_mm_castsi128_pd(mantissa), one), one);
					const auto arg		= _mm_or_si128(_mm_and_si128(tiny, _mm_castpd_si128(z)), _mm_andnot_si128(tiny, safe));
					const auto r		= _mm_castpd_si128(_mm_sqrt_pd(_mm_castsi128_pd(arg)));
					root				= _mm_sub_epi64(r, _mm_and_si128(tiny, _mm_set1_epi64x(511LL << 52)));
				}

				const auto result = _mm_or_si128(root, _mm_and_si128(domain, fallback));
				store_unaligned(out + i, result);
			}

			if (sizeof(T) == 4 ? _mm_movemask_ps(_mm_castsi128_ps(any)) : _mm_movemask_pd(_mm_castsi128_pd(any)))
			{
				support::fenv::report_error(EDOM, CCM_FE_INVALID);
			}

			return i;
		}

		#ifdef CCMATH_X86_MODULE
		template <typename T>
		cpp::size_t roots_avx2(const T * x, T * out, cpp::size_t count) noexcept;
		#elif defined(CCMATH_HAS_SIMD_AVX2) || defined(CCMATH_RUNTIME_X86)
		template <typename T>
		CCM_X86_TARGET("avx2")
		CCM_NEVER_INLINE cpp::size_t roots_avx2(const T * x, T * out, cpp::size_t count) noexcept
		{
			constexpr cpp::size_t lanes = 32 / sizeof(T);
			const auto zero				= _mm256_setzero_si256();
			const auto fallback			= sizeof(T) == 4 ? _mm256_castps_si256(_mm256_set1_ps(rt::sqrt_domain_nan<float>()))
														 : _mm256_castpd_si256(_mm256_set1_pd(rt::sqrt_domain_nan<double>()));
			auto any					= zero;
			cpp::size_t i				= 0;

			for (; count - i >= lanes; i += lanes)
			{
				__m256i v;
				load_unaligned(v, x + i);

				__m256i domain;
				if constexpr (sizeof(T) == 4)
				{
					domain = _mm256_cmpgt_epi32(_mm256_sub_epi32(zero, v), _mm256_set1_epi32(0x007fffff));
				}
				else
				{
					domain = _mm256_cmpgt_epi64(_mm256_sub_epi64(zero, v), _mm256_set1_epi64x(0x000fffffffffffffLL));
				}

				any		  = _mm256_or_si256(any, domain);
				auto safe = _mm256_andnot_si256(domain, v);
				if constexpr (!report_root_invalid)
				{
					if constexpr (sizeof(T) == 4)
					{
						const auto abs	= _mm256_and_si256(v, _mm256_set1_epi32(0x7fffffff));
						const auto diff = _mm256_sub_epi32(_mm256_set1_epi32(0x7f800000), abs);
						safe			= _mm256_or_si256(safe, _mm256_and_si256(_mm256_srli_epi32(diff, 9), _mm256_set1_epi32(0x00400000)));
					}
					else
					{
						const auto abs	= _mm256_and_si256(v, _mm256_set1_epi64x(0x7fffffffffffffffLL));
						const auto diff = _mm256_sub_epi64(_mm256_set1_epi64x(0x7ff0000000000000LL), abs);
						safe			= _mm256_or_si256(safe, _mm256_and_si256(_mm256_srli_epi64(diff, 12), _mm256_set1_epi64x(0x0008000000000000LL)));
					}
				}

				__m256i root;
				if constexpr (sizeof(T) == 4)
				{
					const auto tiny		= _mm256_and_si256(_mm256_cmpgt_epi32(v, zero), _mm256_cmpgt_epi32(_mm256_set1_epi32(0x00800000), v));
					const auto one		= _mm256_set1_ps(1.0f);
					const auto mantissa = _mm256_and_si256(v, tiny);
					const auto z		= _mm256_sub_ps(_mm256_or_ps(_mm256_castsi256_ps(mantissa), one), one);
					const auto arg		= _mm256_or_si256(_mm256_and_si256(tiny, _mm256_castps_si256(z)), _mm256_andnot_si256(tiny, safe));
					const auto r		= _mm256_castps_si256(_mm256_sqrt_ps(_mm256_castsi256_ps(arg)));
					root				= _mm256_sub_epi32(r, _mm256_and_si256(tiny, _mm256_set1_epi32(63 << 23)));
				}
				else
				{
					const auto tiny		= _mm256_and_si256(_mm256_cmpgt_epi64(v, zero), _mm256_cmpgt_epi64(_mm256_set1_epi64x(0x0010000000000000LL), v));
					const auto one		= _mm256_set1_pd(1.0);
					const auto mantissa = _mm256_and_si256(v, tiny);
					const auto z		= _mm256_sub_pd(_mm256_or_pd(_mm256_castsi256_pd(mantissa), one), one);
					const auto arg		= _mm256_or_si256(_mm256_and_si256(tiny, _mm256_castpd_si256(z)), _mm256_andnot_si256(tiny, safe));
					const auto r		= _mm256_castpd_si256(_mm256_sqrt_pd(_mm256_castsi256_pd(arg)));
					root				= _mm256_sub_epi64(r, _mm256_and_si256(tiny, _mm256_set1_epi64x(511LL << 52)));
				}

				const auto result = _mm256_or_si256(root, _mm256_and_si256(domain, fallback));
				store_unaligned(out + i, result);
			}

			if (sizeof(T) == 4 ? _mm256_movemask_ps(_mm256_castsi256_ps(any)) : _mm256_movemask_pd(_mm256_castsi256_pd(any)))
			{
				support::fenv::report_error(EDOM, CCM_FE_INVALID);
			}

			return i;
		}

		#endif
	#elif defined(CCMATH_HAS_SIMD_NEON64)
		// FPCR bits 15 and 12:8 enable floating-point traps.
		inline bool root_traps_enabled() noexcept
		{
		#if defined(CCMATH_COMPILER_MSVC) && defined(_M_ARM64)
			return (_ReadStatusReg(ARM64_FPCR) & 0x9f00) != 0;
		#elif CCM_HAS_BUILTIN(__builtin_arm_rsr64)
			return (__builtin_arm_rsr64("fpcr") & 0x9f00) != 0;
		#elif CCM_HAS_BUILTIN(__builtin_aarch64_get_fpcr)
			return (__builtin_aarch64_get_fpcr() & 0x9f00) != 0;
		#elif defined(CCM_INLINE_ASM)
			unsigned long long control;
			CCM_INLINE_ASM("mrs %0, fpcr" : "=r"(control));
			return (control & 0x9f00) != 0;
		#else
			return true;
		#endif
		}

		// Subtracting the first normal encoding sends zeros and subnormals above the unsigned upper limit.
		inline void roots_128(const float * x, float * out) noexcept
		{
			const auto v	  = vld1q_f32(x);
			const auto offset = vsubq_u32(vreinterpretq_u32_f32(v), vdupq_n_u32(0x00800000u));
			if (vmaxvq_u32(offset) >= 0x7f000000u)
			{
				return exceptional_roots(x, out, 4);
			}

			vst1q_f32(out, vsqrtq_f32(v));
		}

		inline void roots_128(const double * x, double * out) noexcept
		{
			const auto v	  = vld1q_f64(x);
			const auto hi	  = vshrn_n_u64(vreinterpretq_u64_f64(v), 32);
			const auto offset = vsub_u32(hi, vdup_n_u32(0x00100000u));
			if (vmaxv_u32(offset) >= 0x7fe00000u)
			{
				return exceptional_roots(x, out, 2);
			}

			vst1q_f64(out, vsqrtq_f64(v));
		}
	#endif
#endif

		template <typename T>
		constexpr void square_roots(const T * x, T * out, cpp::size_t count) noexcept
		{
			cpp::size_t i = 0;

#if defined(CCMATH_HAS_SIMD_SSE2) || defined(CCMATH_HAS_SIMD_NEON64)
			if constexpr (cpp::is_same_v<T, float> || cpp::is_same_v<T, double>)
			{
				if (count >= 16 / sizeof(T) && rt::use_native_math())
				{
	#if defined(CCMATH_HAS_SIMD_SSE2)
					// Rebasing uses normal operands even under DAZ.
					if ((_mm_getcsr() & _MM_MASK_MASK) != _MM_MASK_MASK)
					{
						return exceptional_roots(x, out, count);
					}
	#elif defined(CCMATH_HAS_SIMD_NEON64)
					if (root_traps_enabled())
					{
						return exceptional_roots(x, out, count);
					}
	#endif
	#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
					if (count >= 32 / sizeof(T)
		#ifndef CCMATH_HAS_SIMD_AVX2
						&& cpu_features().avx2
		#endif
					)
					{
						i = roots_avx2(x, out, count);
					}
	#endif

					constexpr cpp::size_t lanes = 16 / sizeof(T);

	#if defined(CCMATH_HAS_SIMD_SSE2)
					if (count - i >= lanes)
					{
						i += roots_sse2(x + i, out + i, count - i);
					}
	#else
					for (; count - i >= lanes; i += lanes)
					{
						roots_128(x + i, out + i);
					}
	#endif
				}
			}
#endif

			for (; i < count; ++i)
			{
				out[i] = sqrt_impl(x[i]);
			}
		}
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE

/// \endcond
