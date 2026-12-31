#pragma once

#include "../../../config/abi.hpp"
#include "../../../config/arch/check_simd_support.hpp"
#include "../../../cpp/cstdint.hpp"
#include "../../../cpp/type_traits.hpp"

#ifdef CCMATH_HAS_SIMD_NEON64

	#include "../../../config/compiler/msvc.hpp"

	#ifdef CCMATH_COMPILER_MSVC
		#include <arm64_neon.h>
	#else
		#include <arm_neon.h>
	#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template <typename T>
		struct Neon
		{
			using value_type = T;

			static constexpr bool has_fma = true;

			[[nodiscard]] static auto splat(T x) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return vdupq_n_f32(x);
				}
				else
				{
					return vdupq_n_f64(x);
				}
			}

			using vector_type = decltype(splat(T{}));
			using mask_type	  = cpp::conditional_t<cpp::is_same_v<T, float>, uint32x4_t, uint64x2_t>;

			static constexpr cpp::size_t lanes = sizeof(vector_type) / sizeof(T);

			[[nodiscard]] static vector_type load(const T * values) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
				{
					return vfmaq_f32(z, x, y);
				}
				else
				{
					return vfmaq_f64(z, x, y);
				}
			}
		};
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE

#endif
