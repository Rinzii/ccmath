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

#include "../../config/abi.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"
#include "../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../support/bits.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../types/fp_types.hpp"
#include "../../types/sign.hpp"
#include "exp_data.hpp"
#include "exp_helpers.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		inline constexpr auto internal_exp_data_dbl = _internal::exp_data<double>();
		inline constexpr auto & exp_tab_dbl			= internal_exp_data_dbl.tab;
		inline constexpr auto k_exp_table_n_dbl		= (1 << _internal::k_exp_table_bits_dbl);

		inline constexpr auto exp_invLn2N_dbl	= internal_exp_data_dbl.invln2N;
		inline constexpr auto exp_negLn2HiN_dbl = internal_exp_data_dbl.negln2hiN;
		inline constexpr auto exp_negLn2LoN_dbl = internal_exp_data_dbl.negln2loN;
		inline constexpr auto exp_shift_dbl		= internal_exp_data_dbl.shift;

		inline constexpr auto exp_poly_coeff_one_dbl   = internal_exp_data_dbl.poly[5 - k_exp_poly_order_dbl];
		inline constexpr auto exp_poly_coeff_two_dbl   = internal_exp_data_dbl.poly[6 - k_exp_poly_order_dbl];
		inline constexpr auto exp_poly_coeff_three_dbl = internal_exp_data_dbl.poly[7 - k_exp_poly_order_dbl];
		inline constexpr auto exp_poly_coeff_four_dbl  = internal_exp_data_dbl.poly[8 - k_exp_poly_order_dbl];

		constexpr double handle_special_case(ccm::double_t tmp, cpp::uint64_t sign_bits, cpp::uint64_t exponent_int64) // NOLINT
		{
			ccm::double_t scale{};
			ccm::double_t result{};

			if ((exponent_int64 & 0x80000000) == 0)
			{
				// If k > 0 then the exponent of scale might have overflowed by <= 460.
				sign_bits -= 1009ULL << 52;
				scale  = support::bit_cast<double>(sign_bits);
				result = 0x1p1009 * (scale + scale * tmp);
				return result;
			}

			// If k < 0 then we need special care in the subnormal range.
			sign_bits += 1022ULL << 52;
			scale  = support::bit_cast<double>(sign_bits);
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
				result = narrow_eval(hi + lo) - 1.0;

				// Prevent -0.0 with downward rounding.
				if (result == 0.0)
				{
					result = 0.0;
				}
			}

			result = 0x1p-1022 * result; // Smallest normal binary64.

			return result;
		}

		constexpr double exp_double_impl(double x)
		{
			double special{};
			if (support::is_constant_evaluated() && constant_exp_special<false>(x, special))
			{
				return special;
			}

			cpp::uint64_t expo_int64{};
			cpp::uint64_t index{};
			cpp::uint64_t top{};
			cpp::uint64_t sign_bits{};

			ccm::double_t expo{};
			ccm::double_t scaled_input{};
			ccm::double_t rem{};
			ccm::double_t remSqr{};
			ccm::double_t scale{};
			ccm::double_t tail{};
			ccm::double_t tmp{};

			const support::fp::FPBits<double> bits{x};
			const int exponent = bits.get_exponent();
			if (CCM_UNLIKELY(exponent < -54 || exponent >= 9))
			{
				// Avoid raising underflow for tiny x. 0 is a common input.
				if (exponent < -54)
				{
					return 1.0 + x;
				}

				if (exponent >= 10)
				{
					if (bits.is_inf() && bits.is_neg())
					{
						return 0.0;
					}

					if (!bits.is_finite())
					{
						// Returning x here can load a signaling NaN onto the x87 stack.
						return bits.is_nan() ? support::fp::nan_from_inputs(x) : support::fp::FPBits<double>::inf().get_val();
					}

					// Handle underflow
					if (bits.is_neg())
					{
						return support::fp::underflow_result<double>();
					}

					// Handle Overflow
					return support::fp::overflow_result<double>();
				}
			}

			// exp(x) = 2^(expo/N) * exp(r), with exp(rem) in [2^(-1/2N),2^(1/2N)].
			// x = ln2/N*expo + rem, with int expo and rem in [-ln2/2N, ln2/2N].
			scaled_input = exp_invLn2N_dbl * x;

			// scaled_input - expo is in [-1, 1] in non-nearest rounding modes.
			expo	   = narrow_eval(scaled_input + exp_shift_dbl);
			expo_int64 = support::bit_cast<cpp::uint64_t>(static_cast<double>(expo));
			expo -= exp_shift_dbl;

			rem = x + expo * exp_negLn2HiN_dbl + expo * exp_negLn2LoN_dbl;

			// 2^(expo/N) ~= scale * (1 + tail).
			index = 2 * (expo_int64 % k_exp_table_n_dbl);
			top	  = expo_int64 << (52 - k_exp_table_bits_dbl);
			tail  = support::bit_cast<double>(exp_tab_dbl[index]);

			// This is only a valid scale when -1023*N < expo < 1024*N.
			sign_bits = exp_tab_dbl[index + 1] + top;

			// exp(x) = 2^(expo/N) * exp(rem) ~= scale + scale * (tail + exp(rem) - 1).
			// This evaluation is optimized assuming super scalar pipelined execution.
			remSqr = rem * rem;

			// Worst case error is less than (0.5+1.11/N+(abs poly error * 2^53))+0.25/N ulp.
			tmp = tail + rem + remSqr * (exp_poly_coeff_one_dbl + rem * exp_poly_coeff_two_dbl) +
				  remSqr * remSqr * (exp_poly_coeff_three_dbl + rem * exp_poly_coeff_four_dbl);

			// A large x is handled below.
			if (CCM_UNLIKELY(exponent >= 9))
			{
				return handle_special_case(tmp, sign_bits, expo_int64);
			}

			scale = support::bit_cast<double>(sign_bits);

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
			case CCM_FE_TOWARDZERO: return T{-1} + cpp::numeric_limits<T>::epsilon() / 2;
			default				  : return T{-1};
			}
		}

		constexpr double expm1_kernel(double x)
		{
			cpp::uint64_t expo_int64{};
			cpp::uint64_t index{};
			cpp::uint64_t top{};
			cpp::uint64_t sign_bits{};

			ccm::double_t expo{};
			ccm::double_t scaled_input{};
			ccm::double_t rem{};
			ccm::double_t remSqr{};
			ccm::double_t scale{};
			ccm::double_t tail{};
			ccm::double_t tmp{};

			const support::fp::FPBits<double> bits{x};
			const int exponent = bits.get_exponent();
			if (CCM_UNLIKELY(exponent < -54 || exponent >= 9))
			{
				if (exponent < -54)
				{
					return x;
				}

				if (exponent >= 10)
				{
					if (bits.is_inf() && bits.is_neg())
					{
						return -1.0;
					}

					if (!bits.is_finite())
					{
						// Returning x here can load a signaling NaN onto the x87 stack.
						return bits.is_nan() ? support::fp::nan_from_inputs(x) : support::fp::FPBits<double>::inf().get_val();
					}

					if (bits.is_pos())
					{
						return support::fp::overflow_result<double>();
					}
				}

				if (bits.is_neg())
				{
					return expm1_large_negative<double>();
				}
			}

			scaled_input = exp_invLn2N_dbl * x;
			expo		 = narrow_eval(scaled_input + exp_shift_dbl);
			expo_int64	 = support::bit_cast<cpp::uint64_t>(static_cast<double>(expo));
			expo -= exp_shift_dbl;

			rem = x + expo * exp_negLn2HiN_dbl + expo * exp_negLn2LoN_dbl;

			index = 2 * (expo_int64 % k_exp_table_n_dbl);
			top	  = expo_int64 << (52 - k_exp_table_bits_dbl);
			tail  = support::bit_cast<double>(exp_tab_dbl[index]);

			sign_bits = exp_tab_dbl[index + 1] + top;

			remSqr = rem * rem;

			tmp = tail + rem + remSqr * (exp_poly_coeff_one_dbl + rem * exp_poly_coeff_two_dbl) +
				  remSqr * remSqr * (exp_poly_coeff_three_dbl + rem * exp_poly_coeff_four_dbl);
			if (CCM_UNLIKELY(exponent >= 9))
			{
				return handle_special_case(tmp, sign_bits, expo_int64);
			}

			scale = support::bit_cast<double>(sign_bits);

			if (scale >= 0.5 && scale <= 2.0)
			{
				return (scale - 1.0) + scale * tmp;
			}

			return scale + scale * tmp - 1.0;
		}

		constexpr double expm1_double_impl(double x)
		{
			double special{};
			if (support::is_constant_evaluated() && constant_exp_special<true>(x, special))
			{
				return special;
			}

			const support::fp::FPBits<double> bits(x);
			if (CCM_UNLIKELY(!bits.is_finite()))
			{
				if (bits.is_nan())
				{
					return support::fp::nan_from_inputs(x);
				}

				return bits.is_neg() ? -1.0 : x;
			}

			if (bits.abs().uintval() <= support::fp::FPBits<double>(0x1p-54).uintval())
			{
				return support::fp::round_with_small_correction(x, types::Sign::POS);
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
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
