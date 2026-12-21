#pragma once

#include "../../../config/arch/check_simd_support.hpp"

#ifdef CCMATH_HAS_SIMD_NEON64

	#include "../../../config/compiler/msvc.hpp"

	#ifdef CCMATH_COMPILER_MSVC
		#include <arm64_neon.h>
	#else
		#include <arm_neon.h>
	#endif
	#include <cstddef>
	#include <cstdint> // IWYU pragma: keep
	#include <type_traits>

namespace ccm::_internal::simd
{
	template <typename T>
	struct Neon
	{
		using value_type = T;

		static constexpr bool has_fma = true;

		[[nodiscard]] static auto splat(T x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vdupq_n_f32(x);
			}
			else
			{
				return vdupq_n_f64(x);
			}
		}

		using vector_type = decltype(splat(T{}));
		using mask_type	  = std::conditional_t<std::is_same_v<T, float>, uint32x4_t, uint64x2_t>;

		static constexpr std::size_t lanes = sizeof(vector_type) / sizeof(T);

		[[nodiscard]] static vector_type load(const T * values) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vld1q_f32(values);
			}
			else
			{
				return vld1q_f64(values);
			}
		}

		static void store(T * values, vector_type x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				vst1q_f32(values, x);
			}
			else
			{
				vst1q_f64(values, x);
			}
		}

		[[nodiscard]] static T second(vector_type x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vgetq_lane_f32(x, 1);
			}
			else
			{
				return vgetq_lane_f64(x, 1);
			}
		}

		[[nodiscard]] static T first(vector_type x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vgetq_lane_f32(x, 0);
			}
			else
			{
				return vgetq_lane_f64(x, 0);
			}
		}

		[[nodiscard]] static vector_type add(vector_type x, vector_type y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vaddq_f32(x, y);
			}
			else
			{
				return vaddq_f64(x, y);
			}
		}

		[[nodiscard]] static vector_type sub(vector_type x, vector_type y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vsubq_f32(x, y);
			}
			else
			{
				return vsubq_f64(x, y);
			}
		}

		[[nodiscard]] static vector_type mul(vector_type x, vector_type y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vmulq_f32(x, y);
			}
			else
			{
				return vmulq_f64(x, y);
			}
		}

		[[nodiscard]] static vector_type div(vector_type x, vector_type y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vdivq_f32(x, y);
			}
			else
			{
				return vdivq_f64(x, y);
			}
		}

		[[nodiscard]] static mask_type less(vector_type x, vector_type y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vcltq_f32(x, y);
			}
			else
			{
				return vcltq_f64(x, y);
			}
		}

		[[nodiscard]] static vector_type select(mask_type mask, vector_type yes, vector_type no) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vbslq_f32(mask, yes, no);
			}
			else
			{
				return vbslq_f64(mask, yes, no);
			}
		}

		[[nodiscard]] static vector_type abs(vector_type x) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vabsq_f32(x);
			}
			else
			{
				return vabsq_f64(x);
			}
		}

		[[nodiscard]] static vector_type fmadd(vector_type x, vector_type y, vector_type z) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vfmaq_f32(z, x, y);
			}
			else
			{
				return vfmaq_f64(z, x, y);
			}
		}
	};

	template <typename T>
	struct NeonMath
	{
		static constexpr bool has_fma	= Neon<T>::has_fma;
		static constexpr bool available = true;
	#ifdef __clang__
		static constexpr bool use_rounding_intrinsics = false;
	#else
		static constexpr bool use_rounding_intrinsics = true;
	#endif
		static constexpr bool has_native_rounding = true;

		[[nodiscard]] static T fmadd(T x, T y, T z) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vfmas_lane_f32(z, x, vdup_n_f32(y), 0);
			}
			else
			{
	#if defined(CCMATH_COMPILER_MSVC) && CCMATH_COMPILER_MSVC_VER < 1934
				return vfmad_lane_f64(z, x, vdup_n_f64(y), 0);
	#else
				return vget_lane_f64(vfma_f64(vdup_n_f64(z), vdup_n_f64(x), vdup_n_f64(y)), 0);
	#endif
			}
		}

		[[nodiscard]] static T positive_difference(T x, T y) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				const auto rhs = vdup_n_f32(y);
				return vget_lane_f32(vabd_f32(vmax_f32(vdup_n_f32(x), rhs), rhs), 0);
			}
			else
			{
				const auto rhs = vdup_n_f64(y);
				return vget_lane_f64(vabd_f64(vmax_f64(vdup_n_f64(x), rhs), rhs), 0);
			}
		}

		template <int Shift>
		[[nodiscard]] static T add_bits(T x, int increment) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				const auto offset = vdup_n_u32(static_cast<std::uint32_t>(increment) << Shift);
				const auto sum	  = vadd_u32(vreinterpret_u32_f32(vdup_n_f32(x)), offset);
				return vget_lane_f32(vreinterpret_f32_u32(sum), 0);
			}
			else
			{
				const auto offset = vdup_n_u64(static_cast<std::uint64_t>(increment) << Shift);
				const auto sum	  = vadd_u64(vreinterpret_u64_f64(vdup_n_f64(x)), offset);
				return vget_lane_f64(vreinterpret_f64_u64(sum), 0);
			}
		}

		[[nodiscard]] static T sqrt(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vsqrt_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vsqrt_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T ceil(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrndp_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrndp_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T floor(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrndm_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrndm_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T trunc(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrnd_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrnd_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T roundeven(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrndn_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrndn_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T nearbyint(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrndi_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrndi_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T rint(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrndx_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrndx_f64(vdup_n_f64(num)), 0);
			}
		}

		[[nodiscard]] static T round(T num) noexcept
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return vget_lane_f32(vrnda_f32(vdup_n_f32(num)), 0);
			}
			else
			{
				return vget_lane_f64(vrnda_f64(vdup_n_f64(num)), 0);
			}
		}
	};
} // namespace ccm::_internal::simd

#endif
