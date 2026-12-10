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

#include "ccmath/__internal/math/expo/exp2_data.hpp"
#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/fp/nearest_integer.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/types/fp_types.hpp"

#include <cerrno>
#include <cstdint>
#include <limits>

// TODO: Replace with more modern implementation.
CCM_DISABLE_MSVC_WARNING(4056)

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{
		constexpr float exp2_float_impl(float x)
		{
			constexpr auto exp2_data_float		   = _internal::exp2_data<float>();
			constexpr auto lookup_table			   = exp2_data_float.tab;
			constexpr auto polynomial_coefficients = exp2_data_float.poly;
			constexpr auto table_bits			   = exp2_data<float>::table_bits;
			constexpr auto shifted_table_bits	   = exp2_data<float>::shifted_table_bits;

			namespace sp = support;

			std::uint64_t intermediate_value{};
			ccm::double_t corrected_input_double{};

			const auto input_as_double = static_cast<ccm::double_t>(x);
			const auto x_bits		   = support::fp::FPBits<float>(x);

			if (x_bits.abs().get_val() < 0x1p-25F)
			{
				if (x_bits.is_zero())
				{
					return 1.0F;
				}

				sp::fenv::raise_except_if_required(CCM_FE_INEXACT);
				switch (sp::fenv::get_rounding_mode())
				{
				case CCM_FE_UPWARD	  : return x_bits.is_neg() ? 1.0F : 0x1.000002p0F;
				case CCM_FE_DOWNWARD  :
				case CCM_FE_TOWARDZERO: return x_bits.is_neg() ? 0x1.fffffep-1F : 1.0F;
				default				  : return 1.0F;
				}
			}

			if (sp::is_constant_evaluated())
			{
				if (x_bits.is_nan())
				{
					return sp::fp::FPBits<float>::quiet_nan().get_val();
				}

				if (x > -150.0F && x < -126.0F && x != static_cast<float>(static_cast<int>(x)))
				{
					sp::fenv::set_errno_if_required(ERANGE);
				}
			}

			// If |x| >= 128 or x is NaN, then we need to handle the special case.
			if (const std::uint32_t abs_top = sp::top12_bits_of_float(x) & 0x7ff; CCM_UNLIKELY(abs_top >= sp::top12_bits_of_float(128.0F)))
			{
				if (x_bits.is_inf())
				{
					return x_bits.is_neg() ? 0.0F : x;
				}

				// Use floating-point classification instead of raw unsigned bit comparisons so
				// large negative finite inputs do not alias the NaN/Inf branch.
				if (x_bits.is_nan())
				{
					return x + x;
				}

				// Handle overflow
				if (x > 0.0F)
				{
					return sp::fp::overflow_result<float>();
				}

				// Handle underflow
				if (x <= -150.0F)
				{
					return sp::fp::underflow_result<float>();
				}
			}

			// x = k/N + r with r in [-1/(2N), 1/(2N)] and int k.
			corrected_input_double			 = sp::fp::nearest_integer(input_as_double * shifted_table_bits);
			const std::uint64_t lookup_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(corrected_input_double));
			corrected_input_double /= shifted_table_bits; // This is k/N for int k
			const ccm::double_t rem = input_as_double - corrected_input_double;

			// exp2(x) = 2^(k/N) * 2^r ~= s * (C0*r^3 + C1*r^2 + C2*r + 1)
			intermediate_value = lookup_table.at(lookup_index % shifted_table_bits);
			intermediate_value += lookup_index << (52 - table_bits);
			const ccm::double_t scale = sp::uint64_to_double(intermediate_value);
			auto polynomial			  = polynomial_coefficients.back();
			for (auto i = polynomial_coefficients.size() - 1; i > 0; --i)
			{
				polynomial = polynomial * rem + polynomial_coefficients[i - 1];
			}

			return static_cast<float>(scale * (1.0 + rem * polynomial));
		}
	} // namespace impl

	constexpr float exp2_float(float x)
	{
		return impl::exp2_float_impl(x);
	}

} // namespace ccm::_internal
/// \endcond
CCM_RESTORE_MSVC_WARNING()
