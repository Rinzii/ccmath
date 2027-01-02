#pragma once

#include "../../../config/abi.hpp"
#include "../../../config/arch/check_simd_support.hpp"
#include "../../../cpp/cstdint.hpp"
#include "../../../cpp/type_traits.hpp"
#include "unaligned.hpp"
#ifdef CCMATH_HAS_SIMD_SSE2
	#ifdef CCMATH_HAS_SIMD_FMA3
		#include <immintrin.h>
	#else
		#include <emmintrin.h>
	#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template <typename T>
		struct Sse2
		{
			using value_type = T;

	#ifdef CCMATH_HAS_SIMD_FMA3
			static constexpr bool has_fma = true;
	#else
			static constexpr bool has_fma = false;
	#endif

			[[nodiscard]] static auto splat(T x) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_set1_ps(x);
				}
				else
				{
					return _mm_set1_pd(x);
				}
			}

			using vector_type = decltype(splat(T{}));
			using mask_type	  = vector_type;

			static constexpr cpp::size_t lanes = sizeof(vector_type) / sizeof(T);

			[[nodiscard]] static vector_type load(const T * values) noexcept
			{
				vector_type lanes_in;
				load_unaligned(lanes_in, values);
				return lanes_in;
			}

			static void store(T * values, vector_type x) noexcept
			{
				store_unaligned(values, x);
			}

			[[nodiscard]] static T second(vector_type x) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_cvtss_f32(_mm_shuffle_ps(x, x, _MM_SHUFFLE(1, 1, 1, 1)));
				}
				else
				{
					return _mm_cvtsd_f64(_mm_unpackhi_pd(x, x));
				}
			}

			[[nodiscard]] static T first(vector_type x) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_cvtss_f32(x);
				}
				else
				{
					return _mm_cvtsd_f64(x);
				}
			}

			[[nodiscard]] static vector_type add(vector_type x, vector_type y) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_add_ps(x, y);
				}
				else
				{
					return _mm_add_pd(x, y);
				}
			}

			[[nodiscard]] static vector_type sub(vector_type x, vector_type y) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_sub_ps(x, y);
				}
				else
				{
					return _mm_sub_pd(x, y);
				}
			}

			[[nodiscard]] static vector_type mul(vector_type x, vector_type y) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_mul_ps(x, y);
				}
				else
				{
					return _mm_mul_pd(x, y);
				}
			}

			[[nodiscard]] static vector_type div(vector_type x, vector_type y) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_div_ps(x, y);
				}
				else
				{
					return _mm_div_pd(x, y);
				}
			}

			[[nodiscard]] static mask_type less(vector_type x, vector_type y) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_cmplt_ps(x, y);
				}
				else
				{
					return _mm_cmplt_pd(x, y);
				}
			}

			[[nodiscard]] static vector_type select(mask_type mask, vector_type yes, vector_type no) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_or_ps(_mm_and_ps(mask, yes), _mm_andnot_ps(mask, no));
				}
				else
				{
					return _mm_or_pd(_mm_and_pd(mask, yes), _mm_andnot_pd(mask, no));
				}
			}

			[[nodiscard]] static vector_type abs(vector_type x) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_andnot_ps(_mm_set1_ps(-0.0F), x);
				}
				else
				{
					return _mm_andnot_pd(_mm_set1_pd(-0.0), x);
				}
			}

	#ifdef CCMATH_HAS_SIMD_FMA3
			[[nodiscard]] static vector_type fmadd(vector_type x, vector_type y, vector_type z) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return _mm_fmadd_ps(x, y, z);
				}
				else
				{
					return _mm_fmadd_pd(x, y, z);
				}
			}
	#endif
		};
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE

#endif
