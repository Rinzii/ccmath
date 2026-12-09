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

#include "ccmath/__internal/math/misc/gamma_data.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/nearest_integer.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/__internal/support/multiply_add.hpp"
#include "ccmath/__internal/types/double_double.hpp"
#include "ccmath/math/nearest/__floor/kernel.hpp"
#include "ccmath/math/nearest/__floor/policy.hpp"

#include <cerrno>
#include <cstdint>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	namespace detail
	{
		using fp_bits = support::fp::FPBits<double>;

		constexpr bool is_integer(double x) noexcept
		{
			const std::uint64_t x_u				 = support::bit_cast<std::uint64_t>(x);
			const auto x_e						 = static_cast<std::int32_t>((x_u & fp_bits::exponent_mask) >> fp_bits::fraction_length);
			const std::int32_t lsb				 = support::countr_zero(x_u | fp_bits::exponent_mask);
			constexpr std::int32_t unit_exponent = fp_bits::exponent_bias + static_cast<std::int32_t>(fp_bits::fraction_length);

			return x_e + lsb >= unit_exponent;
		}

		template <const auto & Coefficients>
		constexpr double gamma_polynomial(double d) noexcept
		{
			double value = Coefficients.back();
			for (auto i = Coefficients.size() - 1; i > 0; --i)
			{
				value = support::multiply_add(d, value, Coefficients[i - 1]);
			}

			return value;
		}

		constexpr types::DoubleDouble gamma_product(types::DoubleDouble a, types::DoubleDouble b) noexcept
		{
			const double hi = a.hi * b.hi;
			const double lo = types::exact_fma(a.hi, b.hi, -hi) + (a.lo * b.hi + a.hi * b.lo);
			return types::exact_add(hi, lo);
		}

		struct GammaReduction
		{
			double offset;
			types::DoubleDouble product;
			bool divide;
		};

		constexpr GammaReduction gamma_reduce(double x) noexcept
		{
			const auto steps	= static_cast<int>(support::fp::nearest_integer(x - data::k_gamma_base));
			const double offset = x - (data::k_gamma_base + steps);
			types::DoubleDouble product{1.0, 0.0};
			for (int j = 0; j < (steps < 0 ? -steps : steps); ++j)
			{
				product = gamma_product(product, types::two_sum(x, static_cast<double>(steps < 0 ? j : -j - 1)));
			}

			return {offset, product, steps < 0};
		}

		constexpr double positive_factorial(std::int32_t k) noexcept
		{
			types::DoubleDouble result{1.0, 0.0};
			for (std::int32_t i = 2; i < k; ++i)
			{
				result = gamma_product(result, {static_cast<double>(i), 0.0});
			}

			return result.hi;
		}

	} // namespace detail

	template <const auto & Coefficients>
	constexpr double gamma_double_impl(double x) noexcept
	{
		using detail::fp_bits;
		fp_bits xbits(x);

		if (CCM_UNLIKELY(xbits.is_nan() || xbits.is_inf()))
		{
			if (xbits.is_inf() && xbits.is_neg())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				support::fenv::set_errno_if_required(EDOM);
				return fp_bits::quiet_nan().get_val();
			}

			if (xbits.is_signaling_nan())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				return fp_bits::quiet_nan().get_val();
			}

			return x;
		}

		if (CCM_UNLIKELY(xbits.is_zero()))
		{
			support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
			support::fenv::set_errno_if_required(ERANGE);

			return fp_bits::inf(xbits.sign()).get_val();
		}

		if (CCM_UNLIKELY(x <= 0x1p-53 && x >= -0x1p-53))
		{
			if (support::is_constant_evaluated() && xbits.abs().get_val() <= 0x1p-1024)
			{
				return support::fp::constant_overflow<double>(xbits.sign());
			}

			const double d = ((data::k_tiny_a - data::k_tiny_b * x) * x) - data::k_tiny_c;
			const double f = (1.0 / x) + d;
			if (CCM_UNLIKELY(fp_bits(f).is_inf()))
			{
				support::fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
				support::fenv::set_errno_if_required(ERANGE);
			}
			else
			{
				support::fenv::raise_except_if_required(CCM_FE_INEXACT);
			}

			return f;
		}

		if (CCM_UNLIKELY(x >= 0x1.573fae561f648p7))
		{
			return support::fp::overflow_result<double>();
		}

		if (CCM_UNLIKELY(detail::is_integer(x)))
		{
			// Negative integers are domain errors even when their magnitude does not fit in int32_t.
			if (xbits.is_neg())
			{
				support::fenv::raise_except_if_required(CCM_FE_INVALID);
				support::fenv::set_errno_if_required(EDOM);
				return fp_bits::quiet_nan().get_val();
			}

			return detail::positive_factorial(static_cast<std::int32_t>(x));
		}

		if (x < -168.0)
		{
			// Beyond 256, the factorial dominates even the reciprocal of the smallest binary64 distance to a pole.
			if (x < -256.0)
			{
				const auto magnitude = static_cast<std::int64_t>(-x);
				return support::fp::underflow_result<double>((magnitude & 1) == 0 ? types::Sign::NEG : types::Sign::POS);
			}

			// Split the existing recurrence so the denominator stays below 256^128 and only the final quotient can be tiny.
			types::DoubleDouble denominator{x, 0.0};
			for (int j = 1; j < 128; ++j)
			{
				denominator = detail::gamma_product(denominator, {x + j, 0.0});
			}

			const double result = gamma_double_impl<Coefficients>(x + 128.0) / denominator.hi;
			if (fp_bits(result).is_zero())
			{
				return support::fp::underflow_result<double>(fp_bits(result).sign());
			}

			if (fp_bits(result).is_subnormal())
			{
				support::fenv::set_errno_if_required(ERANGE);
			}

			return result;
		}

		const auto reduced = detail::gamma_reduce(x);
		const double f	   = detail::gamma_polynomial<Coefficients>(reduced.offset);

		// The polynomial can overshoot at the last finite arguments. The input cutoff above already excluded genuine overflow.
		if (support::is_constant_evaluated() && x > 171.0 && (f * 0.5) * reduced.product.hi >= 0x1p1023)
		{
			return fp_bits::max_normal().get_val();
		}

		const double result = reduced.divide ? f / reduced.product.hi : f * reduced.product.hi;
		if (CCM_UNLIKELY(fp_bits(result).is_inf()))
		{
			support::fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
			support::fenv::set_errno_if_required(ERANGE);
		}
		else if (CCM_UNLIKELY(result == 0.0 && !xbits.is_neg()))
		{
			support::fenv::set_errno_if_required(ERANGE);
		}

		return result;
	}

	constexpr double gamma_double_impl(double x) noexcept
	{
		return gamma_double_impl<data::k_gamma_double_coeffs>(x);
	}

} // namespace ccm::_internal::impl

/// \endcond
