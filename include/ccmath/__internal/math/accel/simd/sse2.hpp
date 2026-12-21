#pragma once

#include "../../../config/arch/check_simd_support.hpp"

#ifdef CCMATH_HAS_SIMD_SSE2

	#include "../../../predef/unlikely.hpp"
	#include "../../../support/fp/directional_rounding_utils.hpp"
	#include "../../../support/fp/fp_bits.hpp"

	#include <emmintrin.h>

	#include <cstddef>
	#ifdef CCMATH_HAS_SIMD_SSE4_1
		#include <smmintrin.h>
	#endif
	#ifdef CCMATH_HAS_SIMD_FMA3
		#include <immintrin.h>
	#endif
	#include <type_traits>

namespace ccm::_internal::simd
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
			if constexpr (std::is_same_v<T, float>)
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

		static constexpr std::size_t lanes = sizeof(vector_type) / sizeof(T);

		[[nodiscard]] static vector_type load(const T * values) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return _mm_loadu_ps(values);
			}
			else
			{
				return _mm_loadu_pd(values);
			}
		}

		static void store(T * values, vector_type x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				_mm_storeu_ps(values, x);
			}
			else
			{
				_mm_storeu_pd(values, x);
			}
		}

		[[nodiscard]] static T second(vector_type x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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

	template <typename T>
	struct Sse2Math
	{
		using Bits = support::fp::FPBits<T>;
		using Mode = support::fp::rounding_mode;

		static constexpr bool has_fma				  = Sse2<T>::has_fma;
		static constexpr bool available				  = true;
		static constexpr bool use_rounding_intrinsics = true;

	#ifdef CCMATH_HAS_SIMD_SSE4_1
		static constexpr bool has_native_rounding = true;
	#else
		static constexpr bool has_native_rounding = false;
	#endif

	#ifdef CCMATH_HAS_SIMD_FMA3
		[[nodiscard]] static T fmadd(T x, T y, T z) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return _mm_cvtss_f32(_mm_fmadd_ss(_mm_set_ss(x), _mm_set_ss(y), _mm_set_ss(z)));
			}
			else
			{
				return _mm_cvtsd_f64(_mm_fmadd_sd(_mm_set_sd(x), _mm_set_sd(y), _mm_set_sd(z)));
			}
		}
	#endif

		[[nodiscard]] static T positive_difference(T x, T y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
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
			if constexpr (std::is_same_v<T, float>)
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

		[[nodiscard]] static T sqrt(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(num)));
			}
			else
			{
				const auto value = _mm_set_sd(num);
				return _mm_cvtsd_f64(_mm_sqrt_sd(value, value));
			}
		}

		[[nodiscard]] static T ceil(T num) noexcept
		{
	#ifdef CCMATH_HAS_SIMD_SSE4_1
			return round_sse41<_MM_FROUND_TO_POS_INF | _MM_FROUND_NO_EXC>(num);
	#else
			return round_sse2<Mode::eUpward>(num);
	#endif
		}

		[[nodiscard]] static T floor(T num) noexcept
		{
	#ifdef CCMATH_HAS_SIMD_SSE4_1
			return round_sse41<_MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC>(num);
	#else
			return round_sse2<Mode::eDownward>(num);
	#endif
		}

		[[nodiscard]] static T trunc(T num) noexcept
		{
	#ifdef CCMATH_HAS_SIMD_SSE4_1
			return round_sse41<_MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC>(num);
	#else
			return round_sse2<Mode::eTowardZero>(num);
	#endif
		}

		[[nodiscard]] static T round(T num) noexcept
		{
			return round_sse2<Mode::eToNearestFromZero>(num);
		}

	#ifdef CCMATH_HAS_SIMD_SSE4_1
		[[nodiscard]] static T roundeven(T num) noexcept
		{
			return round_sse41<_MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC>(num);
		}

		[[nodiscard]] static T nearbyint(T num) noexcept
		{
			return round_sse41<_MM_FROUND_CUR_DIRECTION | _MM_FROUND_NO_EXC>(num);
		}
	#endif

		[[nodiscard]] static T rint(T num) noexcept
		{
	#ifdef CCMATH_HAS_SIMD_SSE4_1
			return round_sse41<_MM_FROUND_CUR_DIRECTION>(num);
	#else
			const Bits bits(num);
			if (bits.get_exponent() >= static_cast<int>(Bits::fraction_length))
			{
				return bits.is_nan() ? num + num : num;
			}

			const T offset = Bits::create_value(bits.sign(), Bits::exponent_bias + Bits::fraction_length, 0).get_val();
			if constexpr (std::is_same_v<T, float>)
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
	#ifdef CCMATH_HAS_SIMD_SSE4_1
		template <int Direction>
		[[nodiscard]] static T round_sse41(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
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

		template <Mode Direction>
		[[nodiscard]] static T round_sse2(T num) noexcept
		{
			const Bits bits(num);
			if (CCM_UNLIKELY(bits.is_nan()))
			{
				return num + num;
			}

			constexpr bool nearest = Direction == Mode::eToNearestFromZero;
			const bool away		   = (Direction == Mode::eUpward && bits.is_pos()) || (Direction == Mode::eDownward && bits.is_neg());
			const int exponent	   = bits.get_exponent();
			if (exponent < 0)
			{
				const bool to_one = nearest ? exponent == -1 : away && !bits.is_zero();
				return to_one ? Bits::one(bits.sign()).get_val() : Bits::zero(bits.sign()).get_val();
			}

			const auto mask	   = _mm_srl_epi64(_mm_set_epi64x(0, Bits::fraction_mask), _mm_cvtsi32_si128(exponent));
			const auto halfway = _mm_xor_si128(mask, _mm_srli_epi64(mask, 1));
			const auto bias	   = nearest ? halfway : (away ? mask : _mm_setzero_si128());
			if constexpr (std::is_same_v<T, float>)
			{
				const auto sum = _mm_add_epi64(_mm_castps_si128(_mm_set_ss(num)), bias);
				return _mm_cvtss_f32(_mm_castsi128_ps(_mm_andnot_si128(mask, sum)));
			}
			else
			{
				const auto sum = _mm_add_epi64(_mm_castpd_si128(_mm_set_sd(num)), bias);
				return _mm_cvtsd_f64(_mm_castsi128_pd(_mm_andnot_si128(mask, sum)));
			}
		}
	};
} // namespace ccm::_internal::simd

#endif
