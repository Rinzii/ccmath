/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Float sin/cos adapted from LLVM-libc (libc/src/__support/math/sincosf_float_eval.h).

#pragma once

#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"
#include "../../support/bits.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../support/multiply_add.hpp"
#include "../../types/sign.hpp"
#include "sincos_double_impl.hpp"
#include "sincos_float_data.hpp"
#include "sincos_payne_hanek.hpp"

#include <cerrno>
#include <cstdint> // IWYU pragma: keep

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	namespace sincos_float_detail
	{
		using FPBits   = support::fp::FPBits<float>;
		namespace data = sincos_float_data;

		template <bool IsSin>
		constexpr float sincosf_eval(float x)
		{
			FPBits xbits(x);
			const std::uint32_t x_abs = support::bit_cast<std::uint32_t>(x) & 0x7fff'ffffU;

			// sin(+/-0) = +/-0, cos(+/-0) = 1. Returning x preserves the sign of a signed zero.
			if (x_abs == 0)
			{
				return IsSin ? x : 1.0f;
			}

			if (x_abs <= FPBits(0x1p-13F).uintval())
			{
				return IsSin ? support::fp::round_with_small_correction(x, xbits.is_neg() ? types::Sign::POS : types::Sign::NEG)
							 : support::fp::round_with_small_correction(1.0F, types::Sign::NEG);
			}

			double reduced{};
			unsigned k = 0;

			if (x_abs < 0x4880'0000U)
			{
				k = sincos_double_detail::sincos_range_reduction_small(static_cast<double>(x), reduced);
			}
			else
			{
				if (CCM_UNLIKELY(x_abs >= 0x7f80'0000U))
				{
					if (xbits.is_signaling_nan())
					{
						support::fenv::raise_except_if_required(CCM_FE_INVALID);
						return FPBits::quiet_nan().get_val();
					}

					if (x_abs == 0x7f80'0000U)
					{
						support::fenv::set_errno_if_required(EDOM);
						support::fenv::raise_except_if_required(CCM_FE_INVALID);
						// sin/cos of an infinity is a domain error, so return a canonical quiet NaN.
						// Forming it as x + quiet_nan is ill-formed in a constant expression, which
						// rejects floating-point arithmetic that produces a NaN.
						return FPBits::quiet_nan().get_val();
					}

					// x is a quiet NaN here. Return it unchanged so its sign and payload survive.
					return x;
				}

				k = sincos_ph::payne_hanek_reduce(static_cast<double>(x), reduced);
			}

			const float sin_k = data::SIN_K_PI_OVER_8[k];
			const float cos_k = data::SIN_K_PI_OVER_8[k + 4];

			// sin(y) = y + y^3 p1(y^2) and cos(y) = 1 + y^2 q1(y^2) on |y| < pi/16, with float-grade
			// two-term tails (the double kernel uses higher-order polynomials).
			const float y	 = static_cast<float>(reduced);
			const float y_sq = y * y;
			const float p1	 = support::multiply_add(y_sq, 0x1.111112p-7f, -0x1.555556p-3f);
			const float q1	 = support::multiply_add(y_sq, 0x1.54b8bep-5f, -0x1.ffffc4p-2f);
			const float y3	 = y_sq * y;
			const float s1	 = support::multiply_add(y3, p1, y);

			const auto reconstruct = [&](auto sine, auto cosine)
			{
				const auto cos_tail = static_cast<decltype(sine)>(y_sq) * q1;

				// The cos tail is in the else so it is discarded for the sin instantiation rather than
				// left as unreachable code, which MSVC rejects under /W4 (C4702).
				if constexpr (IsSin)
				{
					return static_cast<float>(sine * cos_tail + (cosine * s1 + sine));
				}
				else
				{
					return static_cast<float>(cosine * cos_tail + (cosine - sine * s1));
				}
			};

#ifdef CCM_MATH_HAS_INTERMEDIATE_COMP_IN_FLOAT
			if (!support::is_constant_evaluated())
			{
				return reconstruct(sin_k, cos_k);
			}
#endif

			return reconstruct(static_cast<double>(sin_k), static_cast<double>(cos_k));
		}

	} // namespace sincos_float_detail

	constexpr float sin_float_impl(float x)
	{
		return sincos_float_detail::sincosf_eval<true>(x);
	}

	constexpr float cos_float_impl(float x)
	{
		return sincos_float_detail::sincosf_eval<false>(x);
	}

} // namespace ccm::_internal::impl

/// \endcond

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr float sin_float(float num) noexcept
	{
		return impl::sin_float_impl(num);
	}

	constexpr float cos_float(float num) noexcept
	{
		return impl::cos_float_impl(num);
	}

} // namespace ccm::_internal

/// \endcond
