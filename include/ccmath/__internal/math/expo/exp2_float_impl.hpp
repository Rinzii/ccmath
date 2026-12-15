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

#include "../../predef/compiler_suppression/msvc_compiler_suppression.hpp"
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"	 // IWYU pragma: keep
#include "../../support/bits.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../types/fp_types.hpp"
#include "../accel/simd.hpp"
#include "exp2_data.hpp"

#include <cerrno>
#include <cstdint> // IWYU pragma: keep

// TODO: Replace with more modern implementation.
CCM_DISABLE_MSVC_WARNING(4056)

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{
	namespace impl
	{
		inline constexpr exp2_data<float> exp2_data_float{};

		template <typename T>
		[[nodiscard]] constexpr T exp2_table_index(T scaled) noexcept
		{
			if constexpr (rt::SimdMath<T>::has_native_rounding)
			{
				if (!support::is_constant_evaluated())
				{
					return rt::SimdMath<T>::roundeven(rt::simd_input(scaled));
				}
			}

			constexpr double shift = exp2_data_float.shift_scaled * exp2_data<float>::shifted_table_bits;
			const double value	   = static_cast<double>(scaled);
			const double integer   = (value + shift) - shift;
#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
			return integer;
#else
			const double remainder = value - integer;
			return integer + static_cast<double>(remainder > 0.5) - static_cast<double>(remainder < -0.5);
#endif
		}

		constexpr float exp2_float_impl(float x)
		{
			const auto & lookup_table			 = exp2_data_float.tab;
			const auto & polynomial_coefficients = exp2_data_float.poly;
			constexpr auto table_bits			 = exp2_data<float>::table_bits;
			constexpr auto shifted_table_bits	 = exp2_data<float>::shifted_table_bits;

			namespace sp = support;

			const auto x_bits = support::fp::FPBits<float>(x);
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

			// Check |x| >= 128 and nonfinite inputs before reduction.
			if (CCM_UNLIKELY(x_bits.get_exponent() >= 7))
			{
				if (x_bits.is_inf())
				{
					return x_bits.is_neg() ? 0.0F : x;
				}

				// Negative finite values also sort above +inf as unsigned bits.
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
			const auto input_as_double			 = static_cast<ccm::double_t>(x);
			ccm::double_t corrected_input_double = exp2_table_index(input_as_double * shifted_table_bits);
			const auto lookup_index				 = static_cast<std::uint64_t>(static_cast<std::int64_t>(corrected_input_double));
			corrected_input_double /= shifted_table_bits; // This is k/N for int k
			const ccm::double_t rem = input_as_double - corrected_input_double;

			// exp2(x) = 2^(k/N) * 2^r ~= s * (C0*r^3 + C1*r^2 + C2*r + 1)
			std::uint64_t intermediate_value = lookup_table[lookup_index % shifted_table_bits];
			intermediate_value += lookup_index << (sp::fp::FPBits<double>::fraction_length - table_bits);
			const ccm::double_t scale = sp::bit_cast<double>(intermediate_value);

			constexpr auto last = exp2_data<float>::poly_order - 1;
			auto polynomial		= polynomial_coefficients[last];
			for (auto i = last; i > 0; --i)
			{
				polynomial = (polynomial * rem) + polynomial_coefficients[i - 1];
			}

			return static_cast<float>(scale * (1.0 + (rem * polynomial)));
		}
	} // namespace impl

	constexpr float exp2_float(float x)
	{
		return impl::exp2_float_impl(x);
	}

} // namespace ccm::_internal
/// \endcond
CCM_RESTORE_MSVC_WARNING()
