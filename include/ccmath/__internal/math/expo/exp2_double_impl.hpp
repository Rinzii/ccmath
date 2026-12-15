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

#include "../../predef/unlikely.hpp"
#include "../../support/bits.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/poly_eval.hpp"
#include "../../types/fp_types.hpp"
#include "exp2_data.hpp"

#include <cstdint>
#include <limits> // IWYU pragma: keep

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{

		constexpr double handle_special_cases(ccm::double_t tmp, std::uint64_t sign_bits, std::uint64_t expo_uint64)
		{
			namespace sp = support;

			ccm::double_t scale{};
			ccm::double_t result{};

			// If expo > 0, then the exponent of scale might of overflowed by 1.
			if ((expo_uint64 & 0x80000000) == 0)
			{
				sign_bits -= 1ULL << 52;
				scale  = sp::bit_cast<double>(sign_bits);
				result = 2 * (scale + scale * tmp);

				return result;
			}

			// If k < 0 then we need to take special care with the subnormal range.
			sign_bits += 1022ULL << 52;
			scale  = sp::bit_cast<double>(sign_bits);
			result = scale + scale * tmp;

			// Round result to the right precision before scaling it into the subnormal
			// range to avoid double rounding that can cause 0.5+E/2 ulp error where
			// E is the worst-case ulp error outside the subnormal range.  So this
			// is only useful if the goal is better than 1 ulp worst-case error.
			if (result < 1.0)
			{
				ccm::double_t hi{};
				ccm::double_t lo{};
				lo	   = scale - result + scale * tmp;
				hi	   = 1.0 + result;
				lo	   = 1.0 - hi + result + lo;
				result = (hi + lo) - 1.0;

				// Avoid -0.0 with downward rounding.
				if (result == 0.0)
				{
					result = 0.0;
				}
			}

			result = 0x1p-1022 * result;
			return result;
		}

		constexpr double exp2_double_impl(double x)
		{
			constexpr auto exp2_data_double				 = _internal::exp2_data<double>();
			constexpr auto shift_for_index_calculation	 = exp2_data_double.shift;
			const auto & lookup_table					 = exp2_data_double.tab;
			constexpr auto first_polynomial_coefficient	 = exp2_data_double.poly[0];
			constexpr auto second_polynomial_coefficient = exp2_data_double.poly[1];
			constexpr auto third_polynomial_coefficient	 = exp2_data_double.poly[2];
			constexpr auto fourth_polynomial_coefficient = exp2_data_double.poly[3];
			constexpr auto fifth_polynomial_coefficient	 = exp2_data_double.poly[4];
			constexpr auto table_size					 = (1 << exp2_data<double>::table_bits);
			constexpr auto table_bits					 = exp2_data<double>::table_bits;

			namespace sp = support;

			const sp::fp::FPBits<double> bits{x};

			if (sp::is_constant_evaluated())
			{
				if (bits.is_nan())
				{
					return sp::fp::FPBits<double>::quiet_nan().get_val();
				}

				if (bits.is_finite() && x >= 1024.0)
				{
					return sp::fp::constant_overflow<double>();
				}

				if (bits.is_finite() && x <= -1075.0)
				{
					return sp::fp::constant_underflow<double>();
				}

				// Integral powers of two down to the least subnormal are exact.
				if (bits.is_finite() && x < -1022.0 && x != static_cast<int>(x))
				{
					sp::fenv::set_errno_if_required(ERANGE);
				}
			}

			const int exponent = bits.get_exponent();
			bool needs_scaling = false;
			if (CCM_UNLIKELY(exponent < -54 || exponent >= 9))
			{
				// Avoid pointless underflow for tiny x.
				// 0 Is a common input.
				if (exponent < -54)
				{
					return x + 1.0;
				}

				if (exponent >= 10)
				{
					if (bits.is_inf() && bits.is_neg())
					{
						return 0.0;
					}

					if (!bits.is_finite())
					{
						return x + 1.0;
					}

					// Handle overflow
					if (bits.is_pos())
					{
						return sp::fp::overflow_result<double>();
					}

					// Handle underflow
					if (x <= -1075.0)
					{
						return sp::fp::underflow_result<double>();
					}
				}

				needs_scaling = bits.abs().get_val() > 928.0;
			}

			// exp2(x) = 2^(k/N) * 2^r, with 2^r in [2^(-1/2N),2^(1/2N)].
			// x = k/N + r, with int k and r in [-1/2N, 1/2N].
			const double shifted		   = x + shift_for_index_calculation;
			const std::uint64_t expo_int64 = sp::bit_cast<std::uint64_t>(shifted);	// This is k.
			const ccm::double_t expo	   = shifted - shift_for_index_calculation; // This is k/N for int k
			const auto rem				   = x - expo;

			// 2^(k/N) ~= scale * (1 + tail).
			const std::uint64_t index = 2 * (expo_int64 % table_size);
			const std::uint64_t top	  = expo_int64 << (52 - table_bits);
			const ccm::double_t tail  = sp::bit_cast<double>(lookup_table[index]);

			// This is only a valid scale when -1023*N < k < 1024*N.
			const std::uint64_t sign_bits = lookup_table[index + 1] + top;

			const ccm::double_t remSqr = rem * rem;

			const ccm::double_t tmp = tail + rem * first_polynomial_coefficient +
									  remSqr * (second_polynomial_coefficient + rem * third_polynomial_coefficient) +
									  remSqr * remSqr * (fourth_polynomial_coefficient + rem * fifth_polynomial_coefficient);

			if (CCM_UNLIKELY(needs_scaling))
			{
				return handle_special_cases(tmp, sign_bits, expo_int64);
			}

			const ccm::double_t scale = sp::bit_cast<double>(sign_bits);

			return scale + scale * tmp;
		}
	} // namespace impl

	constexpr double exp2_double(double num)
	{
		return impl::exp2_double_impl(num);
	}

} // namespace ccm::_internal

/// \endcond
