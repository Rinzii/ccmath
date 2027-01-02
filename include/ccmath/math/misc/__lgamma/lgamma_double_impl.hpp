/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code were borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/misc/gamma_data.hpp"
#include "../../../__internal/math/misc/gamma_double_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/nearest_integer.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/support/poly_eval.hpp"
#include "../../../__internal/types/double_double.hpp"
#include "../../basic/__fabs/kernel.hpp"
#include "../../expo/__log/kernel.hpp"
#include "../../expo/__log1p/kernel.hpp"
#include "../../numbers.hpp"
#include "../../trig/__sin/kernel.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		namespace lgamma_detail
		{
			using fp_bits = support::fp::FPBits<double>;

			inline constexpr double k_scaled_stirling_threshold = 0x1p505; // Switch before 1/(1680*x^2) becomes subnormal.
			inline constexpr double k_reflection_threshold		= -32.0;
			inline constexpr double k_log_gamma_center			= 0x1.4ep+1;
			inline constexpr double k_log_gamma_coeffs[]		= {0x1.753887fb60e69p-2,
																   0x1.82c6e571bd481p-1,
																   0x1.dcf9e914df8c4p-3,
																   -0x1.2375fb2d21fe1p-5,
																   0x1.07362bcd5f6afp-7,
																   -0x1.196a22a5ab411p-9,
																   0x1.4a3ee7b5ca388p-11,
																   -0x1.9aad8f2887897p-13,
																   0x1.0977fb7fe6ad1p-14,
																   -0x1.60c1980044130p-16,
																   0x1.de4e78fce8316p-18,
																   -0x1.495155eb7cdafp-19,
																   0x1.ca5b3c7f88ef0p-21,
																   -0x1.3cc7271ded76dp-22,
																   0x1.9657474e938abp-24,
																   -0x1.986bebcb1fc6dp-26,
																   0x1.be2e00dea18f0p-29};

			constexpr double log_abs(double x) noexcept
			{
				return gen::log_gen(gen::abs(x));
			}

			template <bool Reflect = false>
			constexpr double stirling(double x) noexcept
			{
				const double inv_x	= 1.0 / x;
				const double inv_x2 = inv_x * inv_x;
				const double tail	= 1.0 / 1188.0 + inv_x2 * (-691.0 / 360360.0 + inv_x2 / 156.0);
				const double corr	= inv_x * (1.0 / 12.0 + inv_x2 * (-1.0 / 360.0 + inv_x2 * (1.0 / 1260.0 + inv_x2 * (-1.0 / 1680.0 + inv_x2 * tail))));

				const double log_x = gen::log_gen(x);
				if constexpr (Reflect)
				{
					// Folding the reflection terms into Stirling's correction rounds the large product only once.
					constexpr double half_log_half_pi = 0x1.ce6bb25aa1316p-3;
					const double fraction			  = x - support::fp::nearest_integer(x);
					const double log_sine			  = log_abs(gen::sin_gen(numbers::pi_v<double> * fraction));
					const double tail_log			  = (half_log_half_pi - 0.5 * log_x - corr) - log_sine;
					return types::exact_fma(-x, log_x - 1.0, tail_log);
				}
				else
				{
					constexpr double half_log_two_pi = 0x1.d67f1c864beb5p-1;
					const double tail_log			 = (half_log_two_pi - 0.5 * log_x) + corr;
					return types::exact_fma(x, log_x - 1.0, tail_log);
				}
			}

			constexpr double log_gamma_central(double x) noexcept
			{
				return support::polyeval(x - k_log_gamma_center, k_log_gamma_coeffs);
			}

			constexpr float log_gamma_shifted_float(double x) noexcept
			{
				const int steps = static_cast<int>(data::k_gamma_base + 0.5 - x);
				double product	= x;

				for (int i = 1; i < steps; ++i)
				{
					product *= x + static_cast<double>(i);
				}

				return static_cast<float>(log_gamma_central(x + static_cast<double>(steps)) - log_abs(product));
			}

			template <unsigned CompensatedTerms>
			constexpr types::DoubleDouble gamma_numerator(double offset) noexcept
			{
				constexpr auto last = cpp::extent_v<decltype(data::k_gamma_double_coeffs)> - 1;
				static_assert(last % 2 == 1 && CompensatedTerms % 2 == 0 && CompensatedTerms < last);

				const double square = offset * offset;
				double odd			= data::k_gamma_double_coeffs[last];
				double even			= data::k_gamma_double_coeffs[last - 1];

				for (auto i = last - 1; i > CompensatedTerms; i -= 2)
				{
					odd	 = support::multiply_add(square, odd, data::k_gamma_double_coeffs[i - 1]);
					even = support::multiply_add(square, even, data::k_gamma_double_coeffs[i - 2]);
				}

				types::DoubleDouble f{support::multiply_add(offset, odd, even), 0.0};

				for (auto i = CompensatedTerms; i > 0; --i)
				{
					const double term	  = f.hi * offset;
					const double residual = types::exact_fma(f.hi, offset, -term) + f.lo * offset;
					const auto sum		  = types::two_sum(data::k_gamma_double_coeffs[i - 1], term);
					f					  = {sum.hi, sum.lo + (data::k_gamma_double_coeffs_lo[i - 1] + residual)};
				}

				return f;
			}

			constexpr double log_gamma_reduce(double x) noexcept
			{
				if (x >= data::k_gamma_base - 0.5 && x <= data::k_gamma_base + 0.5)
				{
					return log_gamma_central(x);
				}

				const auto reduced = detail::gamma_reduce(x);
				const auto product = reduced.product.hi < 0.0 ? types::DoubleDouble{-reduced.product.hi, -reduced.product.lo} : reduced.product;
				if (!reduced.divide)
				{
					return gen::log_gen(gamma_numerator<0>(reduced.offset).hi * product.hi);
				}

				if (product.hi < 0.5 || product.hi > 8.0)
				{
					return gen::log_gen(support::polyeval(reduced.offset, data::k_gamma_double_coeffs) / product.hi);
				}

				const auto numerator = gamma_numerator<4>(reduced.offset);
				if (gen::abs(numerator.hi - product.hi) >= 0x1p-6 * product.hi)
				{
					const double quotient = numerator.hi / product.hi;
					const double residual = types::exact_fma(-quotient, product.hi, numerator.hi) + (numerator.lo - quotient * product.lo);
					return gen::log_gen(quotient) + residual / numerator.hi;
				}

				constexpr auto last = cpp::extent_v<decltype(data::k_gamma_double_coeffs)> - 1;
				types::DoubleDouble f{data::k_gamma_double_coeffs[last], data::k_gamma_double_coeffs_lo[last]};

				for (auto i = last; i > 0; --i)
				{
					const auto term = detail::gamma_product(f, {reduced.offset, 0.0});
					const auto sum	= types::two_sum(data::k_gamma_double_coeffs[i - 1], term.hi);
					f				= types::exact_add(sum.hi, sum.lo + (data::k_gamma_double_coeffs_lo[i - 1] + term.lo));
				}

				const auto difference = types::two_sum(f.hi - product.hi, f.lo - product.lo);
				const double fraction = difference.hi / product.hi;
				const double residual = types::exact_fma(-fraction, product.hi, difference.hi) + (difference.lo - fraction * product.lo);
				return gen::log1p_gen(fraction) + residual / f.hi;
			}

		} // namespace lgamma_detail

		constexpr double lgamma_double_impl(double x) noexcept
		{
			using lgamma_detail::fp_bits;
			fp_bits xbits(x);

			if (CCM_UNLIKELY(xbits.is_nan()))
			{
				if (xbits.is_signaling_nan())
				{
					support::fenv::raise_except_if_required(CCM_FE_INVALID);
					return fp_bits::quiet_nan().get_val();
				}

				return x;
			}

			if (CCM_UNLIKELY(xbits.is_inf()))
			{
				return fp_bits::inf().get_val();
			}

			if (x >= lgamma_detail::k_scaled_stirling_threshold)
			{
				// The first binary64 argument whose log-gamma exceeds the finite range.
				if (x >= 0x1.754d9278b51a8p1014)
				{
					return support::fp::overflow_result<double>();
				}

				// Subtract before scaling so x * log(x) does not overflow prematurely.
				const double half = (x * 0.5) * (gen::log_gen(x) - 1.0);
				return half >= 0x1p1023 ? fp_bits::max_normal().get_val() : half * 2.0;
			}

			if (CCM_UNLIKELY(xbits.is_zero() || detail::is_integer(x)))
			{
				if (x <= 0.0)
				{
					support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
					support::fenv::set_errno_if_required(ERANGE);
					return fp_bits::inf().get_val();
				}

				if (x <= 2.0)
				{
					return 0.0;
				}
			}

			if (CCM_UNLIKELY(gen::abs(x) <= 0x1p-53))
			{
				return -lgamma_detail::log_abs(x);
			}

			if (CCM_UNLIKELY(x >= 8.0))
			{
				return lgamma_detail::stirling(x);
			}

			if (CCM_UNLIKELY(x < lgamma_detail::k_reflection_threshold))
			{
				return lgamma_detail::stirling<true>(-x);
			}

			return lgamma_detail::log_gamma_reduce(x);
		}

		constexpr float lgamma_float_impl(float x) noexcept
		{
			using Bits = support::fp::FPBits<float>;
			const Bits bits(x);
			if (CCM_UNLIKELY(!bits.is_finite()))
			{
				return bits.is_nan() ? support::fp::nan_from_inputs(x) : Bits::inf().get_val();
			}

			// This is the first binary32 input that would overflow on narrowing.
			if (CCM_UNLIKELY(x >= 0x1.895f1cp121F))
			{
				return support::fp::overflow_result<float>();
			}

			if (x > 0.0F && x <= data::k_gamma_base - 0.5 && !detail::is_integer(x))
			{
				return lgamma_detail::log_gamma_shifted_float(x);
			}

			return static_cast<float>(lgamma_double_impl(static_cast<double>(x)));
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
