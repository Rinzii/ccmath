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

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/helpers/exp_helpers.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/__internal/types/fp_types.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/expo/__exp/exp_data.hpp"

#include <cstdint>
#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	constexpr auto internal_exp_data_dbl	= _internal::exp_data<double>();
	constexpr auto exp_invLn2N_dbl			= internal_exp_data_dbl.invln2N;
	constexpr auto exp_negLn2HiN_dbl		= internal_exp_data_dbl.negln2hiN;
	constexpr auto exp_negLn2LoN_dbl		= internal_exp_data_dbl.negln2loN;
	constexpr auto exp_shift_dbl			= internal_exp_data_dbl.shift;
	constexpr auto exp_tab_dbl				= internal_exp_data_dbl.tab;
	constexpr auto exp_poly_coeff_one_dbl	= internal_exp_data_dbl.poly[5 - k_exp_poly_order_dbl];
	constexpr auto exp_poly_coeff_two_dbl	= internal_exp_data_dbl.poly[6 - k_exp_poly_order_dbl];
	constexpr auto exp_poly_coeff_three_dbl = internal_exp_data_dbl.poly[7 - k_exp_poly_order_dbl];
	constexpr auto exp_poly_coeff_four_dbl	= internal_exp_data_dbl.poly[8 - k_exp_poly_order_dbl];
	constexpr auto k_exp_table_n_dbl		= (1 << _internal::k_exp_table_bits_dbl);

	constexpr double handle_special_case(ccm::double_t tmp, std::uint64_t sign_bits, std::uint64_t exponent_int64) // NOLINT
	{
		ccm::double_t scale{};
		ccm::double_t result{};

		if ((exponent_int64 & 0x80000000) == 0)
		{
			// If k > 0 then the exponent of scale might have overflowed by <= 460.
			sign_bits -= 1009ULL << 52;
			scale  = support::uint64_to_double(sign_bits);
			result = 0x1p1009 * (scale + scale * tmp);
			return result;
		}

		// If k < 0 then we need special care in the subnormal range.
		sign_bits += 1022ULL << 52;
		scale  = support::uint64_to_double(sign_bits);
		result = scale + scale * tmp;
		if (result < 1.0)
		{
			// We need to round y into the correct precision before we can begin scaling it into
			// the subnormal range so that we can avoid double round that could cause a 0.5+E/2 ulp error
			// where E is the worst case ulp error outside the subnormal range.
			ccm::double_t hi{};
			ccm::double_t lo{};
			lo	   = scale - result + scale * tmp;
			hi	   = 1.0 + result;
			lo	   = 1.0 - hi + result + lo;
			result = support::helpers::narrow_eval(hi + lo) - 1.0;
			// Prevent -0.0 with downward rounding.
			if (result == 0.0)
			{
				result = 0.0;
			}
		}

		result = 0x1p-1022 * result;

		return result;
	}

	constexpr double exp_double_impl(double x)
	{
		double special{};
		if (support::is_constant_evaluated() && support::helpers::constant_exp_special<false>(x, special))
		{
			return special;
		}

		std::uint32_t abs_top{};
		std::uint64_t expo_int64{};
		std::uint64_t index{};
		std::uint64_t top{};
		std::uint64_t sign_bits{};

		ccm::double_t expo{};
		ccm::double_t scaled_input{};
		ccm::double_t rem{};
		ccm::double_t remSqr{};
		ccm::double_t scale{};
		ccm::double_t tail{};
		ccm::double_t tmp{};

		abs_top = support::top12_bits_of_double(x) & 0x7ff;
		if (CCM_UNLIKELY(abs_top - support::top12_bits_of_double(0x1p-54) >= support::top12_bits_of_double(512.0) - support::top12_bits_of_double(0x1p-54)))
		{
			// Avoid raising underflow for tiny x. 0 is a common input.
			if (abs_top - support::top12_bits_of_double(0x1p-54) >= 0x80000000)
			{
				return 1.0 + x;
			}

			if (abs_top >= support::top12_bits_of_double(1024.0))
			{
				if (support::double_to_uint64(x) == support::double_to_uint64(-std::numeric_limits<double>::infinity()))
				{
					return 0.0;
				}

				if (abs_top >= support::top12_bits_of_double(std::numeric_limits<double>::infinity()))
				{
					return 1.0 + x;
				}

				// Handle underflow
				if ((support::double_to_uint64(x) >> 63) != 0U)
				{
					return support::fp::underflow_result<double>();
				}

				// Handle Overflow
				return support::fp::overflow_result<double>();
			}

			// A large x is handled below.
			abs_top = 0;
		}

		// exp(x) = 2^(expo/N) * exp(r), with exp(rem) in [2^(-1/2N),2^(1/2N)].
		// x = ln2/N*expo + rem, with int expo and rem in [-ln2/2N, ln2/2N].
		scaled_input = exp_invLn2N_dbl * x;

		// scaled_input - expo is in [-1, 1] in non-nearest rounding modes.
		expo	   = support::helpers::narrow_eval(scaled_input + exp_shift_dbl);
		expo_int64 = support::double_to_uint64(expo);
		expo -= exp_shift_dbl;

		rem = x + expo * exp_negLn2HiN_dbl + expo * exp_negLn2LoN_dbl;

		// 2^(expo/N) ~= scale * (1 + tail).
		index = 2 * (expo_int64 % k_exp_table_n_dbl);
		top	  = expo_int64 << (52 - k_exp_table_bits_dbl);
		tail  = support::uint64_to_double(exp_tab_dbl.at(index));

		// This is only a valid scale when -1023*N < expo < 1024*N.
		sign_bits = exp_tab_dbl.at(index + 1) + top;

		// exp(x) = 2^(expo/N) * exp(rem) ~= scale + scale * (tail + exp(rem) - 1).
		// This evaluation is optimized assuming super scalar pipelined execution.
		remSqr = rem * rem;

		// Worst case error is less than (0.5+1.11/N+(abs poly error * 2^53))+0.25/N ulp.
		tmp = tail + rem + remSqr * (exp_poly_coeff_one_dbl + rem * exp_poly_coeff_two_dbl) +
			  remSqr * remSqr * (exp_poly_coeff_three_dbl + rem * exp_poly_coeff_four_dbl);
		if (CCM_UNLIKELY(abs_top == 0.0))
		{
			return handle_special_case(tmp, sign_bits, expo_int64);
		}

		scale = support::uint64_to_double(sign_bits);

		// Note: tmp == 0 or |tmp| > 2^-65 and scale > 2^-739, so there is no spurious underflow here.
		return scale + scale * tmp;
	}

	constexpr double expm1_series(double x)
	{
		const double tail = 1.0 / 40320.0 + x * (1.0 / 362880.0 + x * (1.0 / 3628800.0 + x / 39916800.0));
		return x + x * x * (0.5 + x * (1.0 / 6.0 + x * (1.0 / 24.0 + x * (1.0 / 120.0 + x * (1.0 / 720.0 + x * (1.0 / 5040.0 + x * tail))))));
	}

	// for finite x at or below -512 exp(x) is under 2^-738
	// so expm1 is -1 or the next value toward zero by rounding mode
	template <typename T>
	[[nodiscard]] constexpr T expm1_large_negative()
	{
		if (!support::is_constant_evaluated())
		{
			support::fenv::raise_except_if_required(CCM_FE_INEXACT);
		}

		// switch on the call itself since a const int would be constant evaluated
		switch (support::fenv::get_rounding_mode())
		{
		case CCM_FE_UPWARD:
		case CCM_FE_TOWARDZERO: return T{-1} + std::numeric_limits<T>::epsilon() / 2;
		default				  : return T{-1};
		}
	}

	constexpr double expm1_kernel(double x)
	{
		std::uint32_t abs_top{};
		std::uint64_t expo_int64{};
		std::uint64_t index{};
		std::uint64_t top{};
		std::uint64_t sign_bits{};

		ccm::double_t expo{};
		ccm::double_t scaled_input{};
		ccm::double_t rem{};
		ccm::double_t remSqr{};
		ccm::double_t scale{};
		ccm::double_t tail{};
		ccm::double_t tmp{};

		abs_top = support::top12_bits_of_double(x) & 0x7ff;
		if (CCM_UNLIKELY(abs_top - support::top12_bits_of_double(0x1p-54) >= support::top12_bits_of_double(512.0) - support::top12_bits_of_double(0x1p-54)))
		{
			if (abs_top - support::top12_bits_of_double(0x1p-54) >= 0x80000000)
			{
				return x;
			}

			if (abs_top >= support::top12_bits_of_double(1024.0))
			{
				if (support::double_to_uint64(x) == support::double_to_uint64(-std::numeric_limits<double>::infinity()))
				{
					return -1.0;
				}

				if (abs_top >= support::top12_bits_of_double(std::numeric_limits<double>::infinity()))
				{
					return x + x;
				}

				if ((support::double_to_uint64(x) >> 63) == 0U)
				{
					return support::fp::overflow_result<double>();
				}
			}

			if ((support::double_to_uint64(x) >> 63) != 0U)
			{
				return expm1_large_negative<double>();
			}

			abs_top = 0;
		}

		scaled_input = exp_invLn2N_dbl * x;
		expo		 = support::helpers::narrow_eval(scaled_input + exp_shift_dbl);
		expo_int64	 = support::double_to_uint64(expo);
		expo -= exp_shift_dbl;

		rem = x + expo * exp_negLn2HiN_dbl + expo * exp_negLn2LoN_dbl;

		index = 2 * (expo_int64 % k_exp_table_n_dbl);
		top	  = expo_int64 << (52 - k_exp_table_bits_dbl);
		tail  = support::uint64_to_double(exp_tab_dbl.at(index));

		sign_bits = exp_tab_dbl.at(index + 1) + top;

		remSqr = rem * rem;

		tmp = tail + rem + remSqr * (exp_poly_coeff_one_dbl + rem * exp_poly_coeff_two_dbl) +
			  remSqr * remSqr * (exp_poly_coeff_three_dbl + rem * exp_poly_coeff_four_dbl);
		if (CCM_UNLIKELY(abs_top == 0.0))
		{
			return handle_special_case(tmp, sign_bits, expo_int64);
		}

		scale = support::uint64_to_double(sign_bits);

		return scale + scale * tmp - 1.0;
	}

	constexpr double expm1_double_impl(double x)
	{
		double special{};
		if (support::is_constant_evaluated() && support::helpers::constant_exp_special<true>(x, special))
		{
			return special;
		}

		if (x == 0.0)
		{
			return x;
		}

		if (support::fp::FPBits<double>(x).abs().uintval() <= support::fp::FPBits<double>(0x1p-54).uintval())
		{
			return support::fp::round_with_small_correction(x, types::Sign::POS);
		}

		if (CCM_UNLIKELY(gen::isnan_gen(x)))
		{
			return std::numeric_limits<double>::quiet_NaN();
		}

		if (x == std::numeric_limits<double>::infinity())
		{
			return std::numeric_limits<double>::infinity();
		}

		if (x == -std::numeric_limits<double>::infinity())
		{
			return -1.0;
		}

		if (x >= 0.25 || x <= -0.25)
		{
			return expm1_kernel(x);
		}

		if (x > 0.0625 || x < -0.0625)
		{
			const double t = expm1_series(x * 0.5);
			return t * (t + 2.0);
		}

		return expm1_series(x);
	}

} // namespace ccm::_internal::impl

/// \endcond
