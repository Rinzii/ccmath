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
#include "../../../cpp/cstdint.hpp"
#include "../../../cpp/type_traits.hpp"

#ifdef CCMATH_HAS_SCALAR_NEON64

	#include "../../../config/compiler/msvc.hpp"

	#ifdef CCMATH_COMPILER_MSVC
		#include <arm64_neon.h>
	#else
		#include <arm_neon.h>
	#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace rt
	{
		template <typename T>
		struct NeonMath
		{
			static constexpr bool has_fma	= true;
			static constexpr bool available = true;
	#ifdef __clang__
			static constexpr bool use_rounding_intrinsics = false;
	#else
			static constexpr bool use_rounding_intrinsics = true;
	#endif
			static constexpr bool has_native_rounding = true;

			[[nodiscard]] static T fmadd(T x, T y, T z) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
				{
					const auto offset = vdup_n_u32(static_cast<cpp::uint32_t>(increment) << Shift);
					const auto sum	  = vadd_u32(vreinterpret_u32_f32(vdup_n_f32(x)), offset);
					return vget_lane_f32(vreinterpret_f32_u32(sum), 0);
				}
				else
				{
					const auto offset = vdup_n_u64(static_cast<cpp::uint64_t>(increment) << Shift);
					const auto sum	  = vadd_u64(vreinterpret_u64_f64(vdup_n_f64(x)), offset);
					return vget_lane_f64(vreinterpret_f64_u64(sum), 0);
				}
			}

			// Normalize the fraction before taking the root so FPCR.FZ cannot flush a subnormal input.
			[[nodiscard]] static T sqrt_subnormal(T num) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					return add_bits<23>(sqrt(add_bits<23>(num, 127) - T(1)), -63); // Bias by 127, rescale the root by 2^-63.
				}
				else
				{
					return add_bits<52>(sqrt(add_bits<52>(num, 1023) - T(1)), -511); // Bias by 1023, rescale the root by 2^-511.
				}
			}

			[[nodiscard]] static T sqrt(T num) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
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
				if constexpr (cpp::is_same_v<T, float>)
				{
					return vget_lane_f32(vrnda_f32(vdup_n_f32(num)), 0);
				}
				else
				{
					return vget_lane_f64(vrnda_f64(vdup_n_f64(num)), 0);
				}
			}
		};
	} // namespace rt

CCM_END_INTERNAL_NAMESPACE

#endif
