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
#include "../../../__internal/cpp/cstring.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/accel/simd/unaligned.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "fmod_impl.hpp"

#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
	#include <immintrin.h>
#elif defined(CCMATH_HAS_SIMD_SSE2)
	#include <emmintrin.h>
#endif

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
#ifdef CCMATH_HAS_SIMD_SSE2
		// Offset each interval to INT32_MIN for an unsigned range check with one signed SSE2 comparison.
		struct reduction_box32
		{
			static constexpr int y_offset	  = (256 - (127 - 32)) << 23;
			static constexpr int y_last		  = INT32_MIN + ((32 + 80) << 23) - 1;
			static constexpr int ratio_offset = (256 - 90) << 23;
			static constexpr int ratio_last	  = INT32_MIN + ((90 + 23) << 23) - 1;
		};
#endif

#if defined(CCMATH_X86_MODULE) && defined(CCMATH_HAS_SIMD_SSE2)
		template <bool Nearest, bool Quotient, bool Fused>
		inline void reduce_block(const float * x, const float * y, float * out, int * quo, unsigned & report) noexcept;

		template <bool Nearest, bool Quotient, bool Fused>
		inline void reduce_block(const double * x, const double * y, double * out, int * quo, unsigned & report) noexcept;
#elif defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
		// Subtracting encodings tests the ratio against powers of two without dividing or quieting signaling NaNs.
		CCM_X86_TARGET("avx2") inline __m256i outside_reduction_box(__m256 x, __m256 y) noexcept
		{
			const auto b	= _mm256_castps_si256(y);
			const auto diff = _mm256_sub_epi32(_mm256_castps_si256(x), b);
			const auto bad_y =
				_mm256_cmpgt_epi32(_mm256_add_epi32(b, _mm256_set1_epi32(reduction_box32::y_offset)), _mm256_set1_epi32(reduction_box32::y_last));
			const auto bad_ratio =
				_mm256_cmpgt_epi32(_mm256_sub_epi32(diff, _mm256_set1_epi32(reduction_box32::ratio_offset)), _mm256_set1_epi32(reduction_box32::ratio_last));
			return _mm256_or_si256(bad_y, bad_ratio);
		}

		template <bool Fused>
		CCM_X86_TARGET("avx2")
		inline __m256i outside_reduction_box(__m256d x, __m256d y) noexcept
		{
			const auto b	= _mm256_castpd_si256(y);
			const auto diff = _mm256_sub_epi64(_mm256_castpd_si256(x), b);
			const auto low	= _mm256_cmpgt_epi64(_mm256_add_epi64(b, _mm256_set1_epi64x((2048LL - (1023 - 256)) << 52)),
												 _mm256_set1_epi64x(INT64_MIN + ((256LL + 512) << 52) - 1));
			const auto high = _mm256_cmpgt_epi64(_mm256_sub_epi64(diff, _mm256_set1_epi64x((2048LL - 700) << 52)),
												 _mm256_set1_epi64x(INT64_MIN + ((700LL + (Fused ? 30 : 25)) << 52) - 1));
			return _mm256_or_si256(low, high);
		}

		// Splitting the quotient and divisor into base-4096 digits keeps each product exact in binary32. See check_reduction.py.
		CCM_X86_TARGET("avx2") inline __m256 split_residual(__m256 a, __m256 b, __m256 q, __m256i n) noexcept
		{
			const auto high = _mm256_and_ps(b, _mm256_castsi256_ps(_mm256_set1_epi32(-4096)));
			const auto low	= _mm256_sub_ps(b, high);
			if (_mm256_movemask_ps(_mm256_cmp_ps(q, _mm256_set1_ps(4096.f), _CMP_GE_OQ)))
			{
				const auto upper = _mm256_cvtepi32_ps(_mm256_and_si256(n, _mm256_set1_epi32(-4096)));
				a				 = _mm256_sub_ps(_mm256_sub_ps(a, _mm256_mul_ps(upper, high)), _mm256_mul_ps(upper, low));
				q				 = _mm256_sub_ps(q, upper);
			}

			return _mm256_sub_ps(_mm256_sub_ps(a, _mm256_mul_ps(q, high)), _mm256_mul_ps(q, low));
		}

		CCM_X86_TARGET("avx2") inline __m256d split_residual(__m256d a, __m256d b, __m256d q) noexcept
		{
			const auto high = _mm256_and_pd(b, _mm256_castsi256_pd(_mm256_set1_epi64x(-0x4000000LL)));
			const auto low	= _mm256_sub_pd(b, high);
			return _mm256_sub_pd(_mm256_sub_pd(a, _mm256_mul_pd(q, high)), _mm256_mul_pd(q, low));
		}

	#if defined(CCMATH_HAS_SIMD_FMA3) || (defined(CCMATH_RUNTIME_X86) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA))
		CCM_X86_TARGET("avx2,fma") inline __m256 fused_residual(__m256 a, __m256 b, __m256 q) noexcept
		{
			return _mm256_fnmadd_ps(q, b, a);
		}

		CCM_X86_TARGET("avx2,fma") inline __m256d fused_residual(__m256d a, __m256d b, __m256d q) noexcept
		{
			return _mm256_fnmadd_pd(q, b, a);
		}
	#endif

		// Truncating division can undershoot a nearest-even quotient by one. A strict comparison with b/2 preserves true ties.
		template <bool Fused, class Vector, class... IntegerQuotient>
		CCM_X86_TARGET("avx2")
		inline Vector reduction_residual(Vector a, Vector b, Vector q, [[maybe_unused]] IntegerQuotient... n) noexcept
		{
			if constexpr (Fused)
			{
				return fused_residual(a, b, q);
			}
			else
			{
				return split_residual(a, b, q, n...);
			}
		}

		template <bool Nearest, bool Quotient, bool Fused>
		CCM_X86_TARGET("avx2")
		inline __m256 finite_reduction(__m256 vx, __m256 vy, __m256 a, __m256 b, int * quo) noexcept
		{
			constexpr int rounding = (Nearest ? _MM_FROUND_TO_NEAREST_INT : _MM_FROUND_TO_ZERO) | _MM_FROUND_NO_EXC;
			const auto q		   = _mm256_round_ps(_mm256_div_ps(a, b), rounding);
			const auto n		   = _mm256_cvttps_epi32(q);
			auto r				   = reduction_residual<Fused>(a, b, q, n);

			if constexpr (Nearest)
			{
				const auto half = _mm256_castsi256_ps(_mm256_sub_epi32(_mm256_castps_si256(b), _mm256_set1_epi32(1 << 23)));
				const auto up	= _mm256_cmp_ps(r, half, _CMP_GT_OQ);
				r				= _mm256_sub_ps(r, _mm256_and_ps(up, b));
				if constexpr (Quotient)
				{
					const auto bits = _mm256_and_si256(_mm256_sub_epi32(n, _mm256_castps_si256(up)), _mm256_set1_epi32(7));

					// The sign input to PSIGND must be nonzero even for x==y.
					const auto signs = _mm256_or_si256(_mm256_castps_si256(_mm256_xor_ps(vx, vy)), _mm256_set1_epi32(1));
					store_unaligned(quo, _mm256_sign_epi32(bits, signs));
				}
			}

			return _mm256_xor_ps(_mm256_and_ps(vx, _mm256_set1_ps(-0.f)), r);
		}

		template <bool Nearest, bool Quotient, bool Fused>
		CCM_X86_TARGET("avx2")
		inline __m256d finite_reduction(__m256d vx, __m256d vy, __m256d a, __m256d b, int * quo) noexcept
		{
			constexpr int rounding = (Nearest ? _MM_FROUND_TO_NEAREST_INT : _MM_FROUND_TO_ZERO) | _MM_FROUND_NO_EXC;
			const auto q		   = _mm256_round_pd(_mm256_div_pd(a, b), rounding);
			auto r				   = reduction_residual<Fused>(a, b, q);

			const auto sign	 = _mm256_set1_pd(-0.0);
			const auto xsign = _mm256_and_pd(sign, vx);
			if constexpr (Nearest)
			{
				const auto half = _mm256_castsi256_pd(_mm256_sub_epi64(_mm256_castpd_si256(b), _mm256_set1_epi64x(1LL << 52)));
				const auto up	= _mm256_cmp_pd(r, half, _CMP_GT_OQ);
				r				= _mm256_sub_pd(r, _mm256_and_pd(up, b));
				if constexpr (Quotient)
				{
					const auto dq	 = _mm256_and_pd(up, _mm256_set1_pd(1.0));
					const auto qsign = _mm256_xor_pd(xsign, _mm256_and_pd(sign, vy));
					const auto n	 = _mm256_cvttpd_epi32(_mm256_xor_pd(qsign, _mm256_add_pd(q, dq)));
					const auto low	 = _mm_and_si128(_mm_abs_epi32(n), _mm_set1_epi32(7));
					store_unaligned(quo, _mm_sign_epi32(low, n));
				}
			}

			return _mm256_xor_pd(r, xsign);
		}

		template <class T>
		CCM_X86_TARGET("avx2")
		inline __m256i magnitude_greater(__m256i a, __m256i b) noexcept
		{
			return sizeof(T) == 4 ? _mm256_cmpgt_epi32(a, b) : _mm256_cmpgt_epi64(a, b);
		}

		template <class T>
		CCM_X86_TARGET("avx2")
		inline __m256i magnitude_equal(__m256i a, __m256i b) noexcept
		{
			return sizeof(T) == 4 ? _mm256_cmpeq_epi32(a, b) : _mm256_cmpeq_epi64(a, b);
		}

		// Mask exceptional lanes so a single NaN doesn't force a scalar divide in every other lane.
		template <bool Nearest, bool Quotient, bool Fused, class T>
		CCM_X86_TARGET("avx2")
		CCM_NEVER_INLINE void mixed_reduction(const T * x, const T * y, T * out, int * quo, __m256i bad, unsigned mask, unsigned & report) noexcept
		{
			constexpr bool single	 = sizeof(T) == 4;
			constexpr unsigned lanes = 32 / sizeof(T);
			const auto zero			 = _mm256_setzero_si256();
			const auto infinity		 = single ? _mm256_set1_epi32(0x7f800000) : _mm256_set1_epi64x(0x7ff0000000000000LL);
			const auto quiet		 = single ? _mm256_set1_epi32(0x00400000) : _mm256_set1_epi64x(0x0008000000000000LL);
			const auto magnitude	 = single ? _mm256_set1_epi32(0x7fffffff) : _mm256_set1_epi64x(0x7fffffffffffffffLL);

			__m256i vx;
			__m256i vy;
			load_unaligned(vx, x);
			load_unaligned(vy, y);

			const auto a	 = _mm256_and_si256(vx, magnitude);
			const auto b	 = _mm256_and_si256(vy, magnitude);
			const auto nan_x = magnitude_greater<T>(a, infinity);
			const auto nan_y = magnitude_greater<T>(b, infinity);
			const auto nan	 = _mm256_or_si256(nan_x, nan_y);

			// The first NaN supplies the payload. Either input may signal.
			const auto payload = _mm256_blendv_epi8(vy, vx, nan_x);
			const auto sx	   = _mm256_and_si256(nan_x, magnitude_equal<T>(_mm256_and_si256(a, quiet), zero));
			const auto sy	   = _mm256_and_si256(nan_y, magnitude_equal<T>(_mm256_and_si256(b, quiet), zero));
			const auto domain  = _mm256_andnot_si256(nan, _mm256_or_si256(magnitude_equal<T>(a, infinity), magnitude_equal<T>(b, zero)));

			// The low byte tracks domain errors and the high byte tracks signaling NaNs.
			const auto domain_mask	  = static_cast<unsigned>(_mm256_movemask_ps(_mm256_castsi256_ps(domain)));
			const auto signaling_mask = static_cast<unsigned>(_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_or_si256(sx, sy))));
			report |= domain_mask | (signaling_mask << 8);

			const auto domain_nan  = single ? _mm256_set1_epi32(-0x00400000) : _mm256_set1_epi64x(-0x0008000000000000LL);
			const auto exceptional = _mm256_blendv_epi8(domain_nan, _mm256_or_si256(quiet, payload), nan);
			const auto special	   = _mm256_or_si256(nan, domain);
			auto result			   = _mm256_blendv_epi8(vx, exceptional, special);

			auto done = _mm256_or_si256(special, _mm256_or_si256(magnitude_equal<T>(a, zero), magnitude_equal<T>(b, infinity)));
			if constexpr (Nearest)
			{
				const auto min	 = single ? _mm256_set1_epi32(0x00ffffff) : _mm256_set1_epi64x(0x001fffffffffffffLL);
				const auto limit = single ? _mm256_sub_epi32(b, _mm256_set1_epi32(0x007fffff)) : _mm256_sub_epi64(b, _mm256_set1_epi64x(0x000fffffffffffffLL));
				done			 = _mm256_or_si256(done, _mm256_and_si256(magnitude_greater<T>(b, min), magnitude_greater<T>(limit, a)));
			}
			else
			{
				done = _mm256_or_si256(done, magnitude_greater<T>(b, a));
			}

			if (mask != (1u << lanes) - 1)
			{
				const auto clean_x = _mm256_andnot_si256(bad, a);
				__m256i regular;
				if constexpr (single)
				{
					const auto clean_y = _mm256_blendv_ps(_mm256_castsi256_ps(b), _mm256_set1_ps(1.f), _mm256_castsi256_ps(bad));
					regular			   = _mm256_castps_si256(finite_reduction<Nearest, Quotient, Fused>(
						_mm256_castsi256_ps(vx), _mm256_castsi256_ps(vy), _mm256_castsi256_ps(clean_x), clean_y, quo));
				}
				else
				{
					const auto clean_y = _mm256_blendv_pd(_mm256_castsi256_pd(b), _mm256_set1_pd(1.), _mm256_castsi256_pd(bad));
					regular			   = _mm256_castpd_si256(finite_reduction<Nearest, Quotient, Fused>(
						_mm256_castsi256_pd(vx), _mm256_castsi256_pd(vy), _mm256_castsi256_pd(clean_x), clean_y, quo));
				}

				result = _mm256_blendv_epi8(regular, result, bad);
			}
			else if constexpr (Quotient)
			{
				cpp::memset(quo, 0, lanes * sizeof(*quo));
			}

			// Unresolved lanes still need both inputs when out aliases either array.
			const auto unresolved = _mm256_andnot_si256(done, bad);
			auto pending =
				static_cast<unsigned>(single ? _mm256_movemask_ps(_mm256_castsi256_ps(unresolved)) : _mm256_movemask_pd(_mm256_castsi256_pd(unresolved)));
			if (!pending)
			{
				store_unaligned(out, result);
				return;
			}

			const auto store = _mm256_xor_si256(unresolved, _mm256_set1_epi32(-1));
			if constexpr (single)
			{
				_mm256_maskstore_ps(out, store, _mm256_castsi256_ps(result));
			}
			else
			{
				_mm256_maskstore_pd(out, store, _mm256_castsi256_pd(result));
			}

			do
			{
				const auto k = support::countr_zero(pending);
				out[k]		 = impl::remainder_kernel<Nearest>(x[k], y[k], Quotient ? quo + k : nullptr);
				pending &= pending - 1;
			} while (pending);
		}

		template <bool Nearest, bool Quotient, bool Fused>
		CCM_X86_TARGET("avx2")
		inline void reduce_block(const float * x, const float * y, float * out, int * quo, unsigned & report) noexcept
		{
			__m256 vx;
			__m256 vy;
			load_unaligned(vx, x);
			load_unaligned(vy, y);

			const auto a	= _mm256_andnot_ps(_mm256_set1_ps(-0.f), vx);
			const auto b	= _mm256_andnot_ps(_mm256_set1_ps(-0.f), vy);
			const auto bad	= outside_reduction_box(a, b);
			const auto mask = _mm256_movemask_ps(_mm256_castsi256_ps(bad));
			if (mask)
			{
				return mixed_reduction<Nearest, Quotient, Fused>(x, y, out, quo, bad, static_cast<unsigned>(mask), report);
			}

			store_unaligned(out, finite_reduction<Nearest, Quotient, Fused>(vx, vy, a, b, quo));
		}

		template <bool Nearest, bool Quotient, bool Fused>
		CCM_X86_TARGET("avx2")
		inline void reduce_block(const double * x, const double * y, double * out, int * quo, unsigned & report) noexcept
		{
			__m256d vx;
			__m256d vy;
			load_unaligned(vx, x);
			load_unaligned(vy, y);

			const auto a	= _mm256_andnot_pd(_mm256_set1_pd(-0.), vx);
			const auto b	= _mm256_andnot_pd(_mm256_set1_pd(-0.), vy);
			const auto bad	= outside_reduction_box<Fused>(a, b);
			const auto mask = _mm256_movemask_pd(_mm256_castsi256_pd(bad));
			if (mask)
			{
				return mixed_reduction<Nearest, Quotient, Fused>(x, y, out, quo, bad, static_cast<unsigned>(mask), report);
			}

			store_unaligned(out, finite_reduction<Nearest, Quotient, Fused>(vx, vy, a, b, quo));
		}

#endif

#ifdef CCMATH_HAS_SIMD_SSE2
		// A 25-bit quotient times either part of the 27-bit split is exact in binary64.
		template <bool Nearest, bool Quotient>
		inline __m128d reduce_pair(__m128d x, __m128d y, int * quo) noexcept
		{
			const auto sign = _mm_set1_pd(-0.);
			const auto a	= _mm_andnot_pd(sign, x);
			const auto b	= _mm_andnot_pd(sign, y);
			const auto n	= _mm_cvttpd_epi32(_mm_div_pd(a, b));
			const auto q	= _mm_cvtepi32_pd(n);
			const auto high = _mm_and_pd(b, _mm_castsi128_pd(_mm_set1_epi64x(-0x4000000LL)));
			const auto low	= _mm_sub_pd(b, high);
			auto r			= _mm_sub_pd(_mm_sub_pd(a, _mm_mul_pd(q, high)), _mm_mul_pd(q, low));
			if constexpr (Nearest)
			{
				// Using the predecessor of b/2 for odd quotients includes the tie in the strict comparison.
				const auto odd	= _mm_and_si128(_mm_unpacklo_epi32(n, n), _mm_set1_epi64x(1));
				const auto half = _mm_castsi128_pd(_mm_sub_epi64(_mm_sub_epi64(_mm_castpd_si128(b), _mm_set1_epi64x(1LL << 52)), odd));

				const auto increment = _mm_cmpgt_pd(r, half);
				r					 = _mm_sub_pd(r, _mm_and_pd(increment, b));
				if constexpr (Quotient)
				{
					const auto change		 = _mm_shuffle_epi32(_mm_castpd_si128(increment), _MM_SHUFFLE(2, 0, 2, 0));
					const auto quotient_bits = _mm_and_si128(_mm_sub_epi32(n, change), _mm_set1_epi32(7));
					const auto signs		 = _mm_shuffle_epi32(_mm_castpd_si128(_mm_xor_pd(x, y)), _MM_SHUFFLE(3, 1, 3, 1));
					const auto mask			 = _mm_srai_epi32(signs, 31);
					const auto signed_bits	 = _mm_sub_epi32(_mm_xor_si128(quotient_bits, mask), mask);
					cpp::memcpy(quo, &signed_bits, 2 * sizeof(*quo));
				}
			}

			return _mm_xor_pd(r, _mm_and_pd(sign, x));
		}

		template <bool Nearest, bool Quotient>
		inline bool reduce_sse2(const double * x, const double * y, double * out, int * quo) noexcept
		{
			__m128d vx;
			__m128d vy;
			load_unaligned(vx, x);
			load_unaligned(vy, y);

			const auto sign = _mm_set1_pd(-0.);
			const auto a	= _mm_castpd_si128(_mm_andnot_pd(sign, vx));
			const auto b	= _mm_castpd_si128(_mm_andnot_pd(sign, vy));
			const auto diff = _mm_sub_epi64(a, b);

			// Subtract before comparing high words so the low-word borrow reaches the sign bit.
			const auto low =
				_mm_cmpgt_epi32(_mm_add_epi32(b, _mm_set1_epi32((2048 - (1023 - 256)) << 20)), _mm_set1_epi32(INT32_MIN + ((256 + 512) << 20) - 1));
			const auto high = _mm_cmpgt_epi32(_mm_sub_epi32(diff, _mm_set1_epi32((2048 - 700) << 20)), _mm_set1_epi32(INT32_MIN + ((700 + 25) << 20) - 1));
			if (_mm_movemask_pd(_mm_castsi128_pd(_mm_or_si128(low, high))))
			{
				return false;
			}

			store_unaligned(out, reduce_pair<Nearest, Quotient>(vx, vy, quo));
			return true;
		}

		template <bool Nearest, bool Quotient>
		inline bool reduce_sse2(const float * x, const float * y, float * out, int * quo) noexcept
		{
			__m128 vx;
			__m128 vy;
			load_unaligned(vx, x);
			load_unaligned(vy, y);

			const auto sign		   = _mm_set1_ps(-0.f);
			auto a				   = _mm_andnot_ps(sign, vx);
			const auto b		   = _mm_andnot_ps(sign, vy);
			const auto denominator = _mm_castps_si128(b);
			const auto diff		   = _mm_sub_epi32(_mm_castps_si128(a), denominator);
			const auto bad_y = _mm_cmpgt_epi32(_mm_add_epi32(denominator, _mm_set1_epi32(reduction_box32::y_offset)), _mm_set1_epi32(reduction_box32::y_last));
			const auto bad_ratio =
				_mm_cmpgt_epi32(_mm_sub_epi32(diff, _mm_set1_epi32(reduction_box32::ratio_offset)), _mm_set1_epi32(reduction_box32::ratio_last));
			if (_mm_movemask_ps(_mm_castsi128_ps(_mm_or_si128(bad_y, bad_ratio))))
			{
				return false;
			}

			const auto n	= _mm_cvttps_epi32(_mm_div_ps(a, b));
			auto q			= _mm_cvtepi32_ps(n);
			const auto high = _mm_and_ps(b, _mm_castsi128_ps(_mm_set1_epi32(-4096)));
			const auto low	= _mm_sub_ps(b, high);
			if (_mm_movemask_ps(_mm_castsi128_ps(_mm_sub_epi32(_mm_set1_epi32((12 << 23) - 1), diff))))
			{
				const auto upper = _mm_cvtepi32_ps(_mm_and_si128(n, _mm_set1_epi32(-4096)));
				a				 = _mm_sub_ps(_mm_sub_ps(a, _mm_mul_ps(upper, high)), _mm_mul_ps(upper, low));
				q				 = _mm_sub_ps(q, upper);
			}

			auto r = _mm_sub_ps(_mm_sub_ps(a, _mm_mul_ps(q, high)), _mm_mul_ps(q, low));

			// The encoding adjustment includes exact ties only for odd n.
			if constexpr (Nearest)
			{
				const auto odd		 = _mm_and_si128(n, _mm_set1_epi32(1));
				const auto half		 = _mm_sub_epi32(_mm_castps_si128(b), _mm_set1_epi32(1 << 23));
				const auto increment = _mm_cmpgt_epi32(_mm_add_epi32(_mm_castps_si128(r), odd), half);
				r					 = _mm_sub_ps(r, _mm_and_ps(_mm_castsi128_ps(increment), b));
				if constexpr (Quotient)
				{
					const auto bits	 = _mm_and_si128(_mm_sub_epi32(n, increment), _mm_set1_epi32(7));
					const auto signs = _mm_srai_epi32(_mm_castps_si128(_mm_xor_ps(vx, vy)), 31);
					store_unaligned(quo, _mm_sub_epi32(_mm_xor_si128(bits, signs), signs));
				}
			}

			store_unaligned(out, _mm_xor_ps(_mm_and_ps(vx, sign), r));
			return true;
		}

		// For nearest-even a zero quotient includes x = y/2. Require a normal half so subtracting an exponent bit is exact.
		template <bool Nearest, bool Quotient, class T>
		inline cpp::size_t zero_prefix_sse2(const T * x, const T * y, T * out, int * q, cpp::size_t end) noexcept
		{
			constexpr cpp::size_t lanes = 16 / sizeof(T);
			const auto abs_mask			= sizeof(T) == 4 ? _mm_set1_epi32(0x7fffffff) : _mm_set1_epi64x(0x7fffffffffffffffLL);

			// A single nonzero quotient shouldn't force us to give up on the rest of the array.
			unsigned budget = 0;
			cpp::size_t i	= 0;

			for (; i < end; i += lanes)
			{
				__m128i vx;
				__m128i vy;
				load_unaligned(vx, x + i);
				load_unaligned(vy, y + i);

				const auto a		  = _mm_and_si128(abs_mask, vx);
				const auto b		  = _mm_and_si128(abs_mask, vy);
				constexpr int unit	  = sizeof(T) == 4 ? (1 << 23) : (1 << 20);
				constexpr int maximum = sizeof(T) == 4 ? (255 << 23) : (2047 << 20);
				const auto outside =
					_mm_cmpgt_epi32(_mm_add_epi32(b, _mm_set1_epi32(INT32_MAX - 2 * unit + 1)), _mm_set1_epi32(INT32_MIN + maximum - 2 * unit - 1));
				bool all_below;
				if constexpr (sizeof(T) == 4)
				{
					const auto diff		= _mm_sub_epi32(a, b);
					const auto adjusted = Nearest ? _mm_add_epi32(diff, _mm_set1_epi32((1 << 23) - 1)) : diff;
					const auto ok		= _mm_andnot_si128(outside, adjusted);
					all_below			= (_mm_movemask_ps(_mm_castsi128_ps(ok)) == 15);
				}
				else
				{
					const auto diff		= _mm_sub_epi64(a, b);
					const auto adjusted = Nearest ? _mm_add_epi64(diff, _mm_set1_epi64x((1LL << 52) - 1)) : diff;
					const auto ok		= _mm_andnot_si128(outside, adjusted);
					all_below			= (_mm_movemask_pd(_mm_castsi128_pd(ok)) == 3);
				}

				if (!all_below)
				{
					if (budget < 2)
					{
						break;
					}

					budget -= 2;

					for (cpp::size_t j = i; j < i + lanes; ++j)
					{
						out[j] = impl::remainder_kernel<Nearest>(x[j], y[j], Quotient ? q + j : nullptr);
					}
					continue;
				}

				budget = budget < 8 ? budget + 1 : budget;
				store_unaligned(out + i, vx);
				if constexpr (Quotient)
				{
					cpp::memset(q + i, 0, lanes * sizeof(*q));
				}
			}

			return i;
		}
	#ifdef CCMATH_X86_MODULE
		template <bool Nearest, bool Quotient, class T>
		inline cpp::size_t zero_prefix_avx2(const T * x, const T * y, T * out, int * q, cpp::size_t end) noexcept;
	#elif defined(CCMATH_HAS_SIMD_AVX2) || defined(CCMATH_RUNTIME_X86)

		template <bool Nearest, bool Quotient, class T>
		CCM_X86_TARGET("avx2")
		inline cpp::size_t zero_prefix_avx2(const T * x, const T * y, T * out, int * q, cpp::size_t end) noexcept
		{
			constexpr cpp::size_t lanes = 32 / sizeof(T);
			const auto abs_mask			= sizeof(T) == 4 ? _mm256_set1_epi32(0x7fffffff) : _mm256_set1_epi64x(0x7fffffffffffffffLL);
			cpp::size_t i				= 0;

			for (; i < end; i += lanes)
			{
				__m256i vx;
				__m256i vy;
				load_unaligned(vx, x + i);
				load_unaligned(vy, y + i);

				const auto a		  = _mm256_and_si256(abs_mask, vx);
				const auto b		  = _mm256_and_si256(abs_mask, vy);
				constexpr int unit	  = sizeof(T) == 4 ? (1 << 23) : (1 << 20);
				constexpr int maximum = sizeof(T) == 4 ? (255 << 23) : (2047 << 20);
				const auto outside =
					_mm256_cmpgt_epi32(_mm256_add_epi32(b, _mm256_set1_epi32(INT32_MAX - 2 * unit + 1)), _mm256_set1_epi32(INT32_MIN + maximum - 2 * unit - 1));
				if constexpr (sizeof(T) == 4)
				{
					const auto diff		= _mm256_sub_epi32(a, b);
					const auto adjusted = Nearest ? _mm256_add_epi32(diff, _mm256_set1_epi32((1 << 23) - 1)) : diff;
					const auto ok		= _mm256_andnot_si256(outside, adjusted);
					if (_mm256_movemask_ps(_mm256_castsi256_ps(ok)) != 255)
					{
						break;
					}
				}
				else
				{
					const auto diff		= _mm256_sub_epi64(a, b);
					const auto adjusted = Nearest ? _mm256_add_epi64(diff, _mm256_set1_epi64x((1LL << 52) - 1)) : diff;
					const auto ok		= _mm256_andnot_si256(outside, adjusted);
					if (_mm256_movemask_pd(_mm256_castsi256_pd(ok)) != 15)
					{
						break;
					}
				}

				store_unaligned(out + i, vx);
				if constexpr (Quotient)
				{
					cpp::memset(q + i, 0, lanes * sizeof(*q));
				}
			}

			return i;
		}

	#endif
		// Report invalid after restoring MXCSR so the caller sees the original rounding mode.
		template <bool Nearest, bool Quotient, typename T>
		CCM_NEVER_INLINE void cold_block(const T * x, const T * y, T * out, int * q, unsigned & report) noexcept
		{
			constexpr cpp::size_t lanes = 16 / sizeof(T);

			for (cpp::size_t j = 0; j < lanes; ++j)
			{
				using Bits = support::fp::FPBits<T>;
				const Bits xb(x[j]), yb(y[j]);
				using U		 = typename Bits::storage_type;
				const auto a = xb.abs().uintval(), b = yb.abs().uintval();
				if ((a | b) < (U(2) << Bits::fraction_length) && b != 0)
				{
					out[j] = impl::reduce_tiny<Nearest>(xb, yb, Quotient ? q + j : nullptr);
					continue;
				}

				if (xb.is_nan() || yb.is_nan())
				{
					if constexpr (Quotient)
					{
						q[j] = 0;
					}

					if (xb.is_signaling_nan() || yb.is_signaling_nan())
					{
						report |= 256;
					}

					const auto src = xb.is_nan() ? xb : yb;
					out[j]		   = Bits::quiet_nan(src.sign(), src.get_mantissa()).get_val();
				}
				else if (xb.is_inf() || yb.is_zero())
				{
					if constexpr (Quotient)
					{
						q[j] = 0;
					}

					report |= 1;
					out[j] = Bits::quiet_nan(types::Sign::NEG).get_val();
				}
				else if (xb.is_zero() || yb.is_inf())
				{
					if constexpr (Quotient)
					{
						q[j] = 0;
					}

					out[j] = x[j];
				}
				else
				{
					out[j] = impl::remainder_kernel<Nearest>(x[j], y[j], Quotient ? q + j : nullptr);
				}
			}
		}

		// Only pass pointers and counts across the AVX2 boundary to keep vector instructions out of the SSE2 caller.
		template <bool Wide, bool Fused, bool Nearest, bool Quotient, typename T>
		CCM_ALWAYS_INLINE cpp::size_t packed_remainders(const T * x, const T * y, T * out, int * q, cpp::size_t count) noexcept
		{
			constexpr cpp::size_t lanes = (Wide ? 32 : 16) / sizeof(T);
			unsigned report				= 0;
			const auto original			= _mm_getcsr();
			if ((original & _MM_MASK_MASK) != _MM_MASK_MASK)
			{
				return 0;
			}

			const cpp::size_t end = count - count % lanes;
			cpp::size_t i		  = 0;

	#if defined(CCMATH_HAS_SIMD_AVX2) || defined(CCMATH_RUNTIME_X86)
			if constexpr (Wide)
			{
				i = zero_prefix_avx2<Nearest, Quotient>(x, y, out, q, end);
			}
			else
	#endif
			{
				i = zero_prefix_sse2<Nearest, Quotient>(x, y, out, q, end);
			}

			if (i == end)
			{
				return end;
			}

			// Reload MXCSR because the SSE2 prefix may have raised FE_INVALID.
			_mm_setcsr((Wide ? original : _mm_getcsr()) | _MM_ROUND_TOWARD_ZERO);

			for (; i < end; i += lanes)
			{
				int * const quo = Quotient ? q + i : nullptr;

	#if defined(CCMATH_HAS_SIMD_AVX2) || defined(CCMATH_RUNTIME_X86)
				if constexpr (Wide)
				{
					reduce_block<Nearest, Quotient, Fused>(x + i, y + i, out + i, quo, report);
				}
				else
	#endif
				{
					if (!reduce_sse2<Nearest, Quotient>(x + i, y + i, out + i, quo))
					{
						cold_block<Nearest, Quotient>(x + i, y + i, out + i, quo, report);
					}
				}
			}

			// Discard inexact from quotient conversion and division while preserving the caller's flags and any scalar exceptions.
			constexpr unsigned keep = _MM_EXCEPT_MASK & ~static_cast<unsigned>(_MM_EXCEPT_INEXACT);
			_mm_setcsr(original | (_mm_getcsr() & keep));
			if (report)
			{
				if (report & 255)
				{
					support::fenv::set_errno_if_required(EDOM);
				}

				support::fenv::raise_except_if_required(CCM_FE_INVALID);
			}

			return end;
		}

	#ifdef CCMATH_X86_MODULE
		template <bool Nearest, bool Quotient, class T>
		cpp::size_t reduce_avx2(const T * x, const T * y, T * out, int * q, cpp::size_t count) noexcept;

		template <bool Nearest, bool Quotient, class T>
		cpp::size_t reduce_avx2_fma(const T * x, const T * y, T * out, int * q, cpp::size_t count) noexcept;
	#elif defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
		template <bool Nearest, bool Quotient, class T>
		CCM_X86_TARGET("avx2")
		CCM_NEVER_INLINE cpp::size_t reduce_avx2(const T * x, const T * y, T * out, int * q, cpp::size_t count) noexcept
		{
			return packed_remainders<true, false, Nearest, Quotient>(x, y, out, q, count);
		}

		#if defined(CCMATH_HAS_SIMD_FMA3) || (defined(CCMATH_RUNTIME_X86) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA))
		template <bool Nearest, bool Quotient, class T>
		CCM_X86_TARGET("avx2,fma")
		CCM_NEVER_INLINE cpp::size_t reduce_avx2_fma(const T * x, const T * y, T * out, int * q, cpp::size_t count) noexcept
		{
			return packed_remainders<true, true, Nearest, Quotient>(x, y, out, q, count);
		}
		#endif
	#endif
#endif

		template <bool Nearest, bool Quotient, typename T>
		constexpr void remainders(const T * x, const T * y, T * out, int * q, cpp::size_t count) noexcept
		{
			cpp::size_t i = 0;
#ifdef CCMATH_HAS_SIMD_SSE2
			if constexpr (cpp::is_same_v<T, float> || cpp::is_same_v<T, double>)
			{
				if (!support::is_constant_evaluated() && count >= 16 / sizeof(T))
				{
	#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
					if (count >= 32 / sizeof(T)
		#ifndef CCMATH_HAS_SIMD_AVX2
						&& cpu_features().avx2
		#endif
					)
					{
		#if defined(CCMATH_HAS_SIMD_FMA3)
						i = reduce_avx2_fma<Nearest, Quotient>(x, y, out, q, count);
		#elif defined(CCMATH_RUNTIME_X86) && !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA)
						i = cpu_features().fma ? reduce_avx2_fma<Nearest, Quotient>(x, y, out, q, count) : reduce_avx2<Nearest, Quotient>(x, y, out, q, count);
		#else
						i = reduce_avx2<Nearest, Quotient>(x, y, out, q, count);
		#endif
					}
					else
	#endif
					{
						i = packed_remainders<false, false, Nearest, Quotient>(x, y, out, q, count);
					}
				}
			}
#endif

			for (; i < count; ++i)
			{
				out[i] = impl::remainder_kernel<Nearest>(x[i], y[i], Quotient ? q + i : nullptr);
			}
		}
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE

/// \endcond
