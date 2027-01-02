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
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/support/math_support.hpp"
#include "../../../__internal/types/sign.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T>
		CCM_NEVER_INLINE constexpr auto fdim(T x, T y) -> cpp::enable_if_t<cpp::is_floating_point_v<T>, T>
		{
			using FPBits_t = typename support::fp::FPBits<T>;
			const FPBits_t x_bits(x);
			const FPBits_t y_bits(y);

			if (CCM_UNLIKELY(x_bits.is_nan() || y_bits.is_nan()))
			{
				return support::fp::nan_from_inputs(x, y);
			}

			if (x <= y)
			{
				return static_cast<T>(+0.0);
			}

			if (x_bits.is_finite() && y_bits.is_finite())
			{
				const T large	= x > -y ? x : -y;
				const T smaller = x > -y ? -y : x;
				constexpr T max = cpp::numeric_limits<T>::max();
				if (smaller > T{0} && large >= max / 2 && smaller > max - large)
				{
					// The gap from large to max is exact in the top binade.
					const T excess = smaller - (max - large);
					constexpr T ulp =
						max - FPBits_t::create_value(types::Sign::POS, FPBits_t::max_biased_exponent - 1, FPBits_t::significand_mask - 1).get_val();
					int mode = support::fenv::get_rounding_mode();

					// ReSharper disable once CppUnreachableCode
					const T threshold = mode == CCM_FE_UPWARD ? 0 : (mode == CCM_FE_TONEAREST ? ulp / 2 : ulp);
					if (excess >= threshold)
					{
						return support::fp::overflow_result<T>();
					}

					support::fenv::raise_except_if_required(CCM_FE_INEXACT);
					return max;
				}

				if (support::is_constant_evaluated() && support::fenv::constant_eval_rounding_mode() != CCM_FE_TONEAREST)
				{
					T difference{};
					T residual{};
					support::fast_two_sum(difference, residual, large, smaller);
					return residual == T{0} ? difference : support::fp::round_with_small_correction(difference, FPBits_t{residual}.sign());
				}
			}

			return x - y;
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
