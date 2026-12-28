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
#include "../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../support/bits.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../types/dyadic_float.hpp"
#include "../../types/fp_types.hpp"
#include "../../types/sign.hpp"
#include "exp_data.hpp"
#include "exp_double_impl.hpp"
#include "exp_helpers.hpp"

#include <cstdint> // IWYU pragma: keep
#include <limits>

// TODO: Replace with more modern implementation.

CCM_DISABLE_MSVC_WARNING(4056)

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	inline constexpr auto internal_exp_data_flt = _internal::exp_data<float>();
	inline constexpr auto exp_inv_ln2_N_flt		= internal_exp_data_flt.invln2_scaled;
	inline constexpr auto exp_shift_flt			= internal_exp_data_flt.shift;
	inline constexpr auto & exp_tab_flt			= internal_exp_data_flt.tab;
	inline constexpr auto & exp_poly_scaled_flt = internal_exp_data_flt.poly_scaled;
	inline constexpr auto k_exp_table_n_flt		= (1 << _internal::k_exp_table_bits_flt);

	constexpr float exp_float_impl(float x)
	{
		float special{};
		if (support::is_constant_evaluated() && constant_exp_special<false>(x, special))
		{
			return special;
		}

		std::uint64_t expo_int64{};
		std::uint64_t tmp{};

		ccm::double_t expo{};
		ccm::double_t scaled_input{};
		ccm::double_t rem{};
		ccm::double_t remSqr{};
		ccm::double_t result{};
		ccm::double_t scale{};

		const support::fp::FPBits<float> bits{x};

		if (CCM_UNLIKELY(bits.abs().uintval() >= support::bit_cast<std::uint32_t>(88.0F)))
		{
			// |x| >= 88 or x is nan.
			if (bits.is_inf() && bits.is_neg())
			{
				return 0.0F;
			}

			if (!bits.is_finite())
			{
				return bits.is_nan() ? support::fp::nan_from_inputs(x) : x;
			}

			// Handle overflow
			if (x > 0x1.62e42ep6F) // x > log(0x1p128) ~= 88.72
			{
				return support::fp::overflow_result<float>();
			}

			// Handle underflow
			if (x < -0x1.9fe368p6F) // x < log(0x1p-150) ~= -103.97
			{
				return support::fp::underflow_result<float>();
			}
		}

		// x*N/Ln2 = k + r with r in [-1/2, 1/2] and int k.
		scaled_input = exp_inv_ln2_N_flt * static_cast<ccm::double_t>(x);

		/*
		 * Round and convert z to int, the result is in [-150*N, 128*N] and
		 * ideally ties-to-even rule is used, otherwise the magnitude of r
		 * can be bigger which gives larger approximation error.
		 */
		expo	   = narrow_eval(scaled_input + exp_shift_flt); // Must be double
		expo_int64 = support::bit_cast<std::uint64_t>(static_cast<double>(expo));
		expo -= exp_shift_flt;
		rem = scaled_input - expo;

		// exp(x) = 2^(k/N) * 2^(r/N) ~= s * (C0*r^3 + C1*r^2 + C2*r + 1)
		tmp = static_cast<std::uint64_t>(exp_tab_flt[expo_int64 % k_exp_table_n_flt]);
		tmp += (expo_int64 << (52 - k_exp_table_bits_flt));
		scale		 = support::bit_cast<double>(tmp);
		scaled_input = exp_poly_scaled_flt[0] * rem + exp_poly_scaled_flt[1];
		remSqr		 = rem * rem;
		result		 = exp_poly_scaled_flt[2] * rem + 1.0F;
		result		 = scaled_input * remSqr + result;
		result		 = scale * result;

		return static_cast<float>(result);
	}

	constexpr float expm1_series(float x)
	{
		// On |x| <= 1/4 the relative Taylor remainder is below 2^-39.
		const double z	= x;
		const double z2 = z * z;
		const double z4 = z2 * z2;
		const double lo = (0.5 + z * (1.0 / 6)) + z2 * (1.0 / 24 + z * (1.0 / 120));
		const double hi = (1.0 / 720 + z * (1.0 / 5040)) + z2 * (1.0 / 40320 + z * (1.0 / 362880));
		return static_cast<float>(z + z2 * (lo + z4 * hi));
	}

	inline constexpr float expm1_float_first_unsaturated = -0x1.154244p+4F;

	constexpr float expm1_kernel(float x)
	{
		std::uint64_t expo_int64{};
		std::uint64_t tmp{};

		ccm::double_t expo{};
		ccm::double_t scaled_input{};
		ccm::double_t rem{};
		ccm::double_t remSqr{};
		ccm::double_t result{};
		ccm::double_t scale{};

		const support::fp::FPBits<float> bits{x};

		if (CCM_UNLIKELY(bits.abs().uintval() >= support::bit_cast<std::uint32_t>(88.0F)))
		{
			if (bits.is_inf() && bits.is_neg())
			{
				return -1.0F;
			}

			if (!bits.is_finite())
			{
				return bits.is_nan() ? support::fp::nan_from_inputs(x) : x;
			}

			if (x > 0x1.62e42ep6F)
			{
				return support::fp::overflow_result<float>();
			}
		}

		if (x < expm1_float_first_unsaturated)
		{
			return support::fp::round_with_small_correction(-1.0F, types::Sign::POS);
		}

		scaled_input = exp_inv_ln2_N_flt * static_cast<ccm::double_t>(x);
		expo		 = narrow_eval(scaled_input + exp_shift_flt);
		expo_int64	 = support::bit_cast<std::uint64_t>(static_cast<double>(expo));
		expo -= exp_shift_flt;
		rem = scaled_input - expo;

		tmp = static_cast<std::uint64_t>(exp_tab_flt[expo_int64 % k_exp_table_n_flt]);
		tmp += (expo_int64 << (52 - k_exp_table_bits_flt));
		scale		 = support::bit_cast<double>(tmp);
		scaled_input = exp_poly_scaled_flt[0] * rem + exp_poly_scaled_flt[1];
		remSqr		 = rem * rem;
		result		 = exp_poly_scaled_flt[2] * rem + 1.0F;
		result		 = scaled_input * remSqr + result;

		return static_cast<float>(scale * result - 1.0);
	}

	constexpr float expm1_float_impl(float x)
	{
		float special{};
		if (support::is_constant_evaluated() && constant_exp_special<true>(x, special))
		{
			return special;
		}

		const support::fp::FPBits<float> bits(x);
		if (CCM_UNLIKELY(!bits.is_finite()))
		{
			if (bits.is_nan())
				return support::fp::nan_from_inputs(x);
			return bits.is_neg() ? -1.0F : x;
		}
		if (bits.abs().uintval() <= support::fp::FPBits<float>(0x1p-25F).uintval())
		{
			return support::fp::round_with_small_correction(x, types::Sign::POS);
		}

		if (support::is_constant_evaluated() && support::fenv::constant_eval_rounding_mode() != CCM_FE_TONEAREST && x >= expm1_float_first_unsaturated)
		{
			const types::DyadicFloat<64> wide(expm1_double_impl(static_cast<double>(x)));
			return wide.generic_as<float, false>();
		}

		if (x >= 0.25F || x <= -0.25F)
		{
			return expm1_kernel(x);
		}

		return expm1_series(x);
	}

} // namespace ccm::_internal::impl

/// \endcond

CCM_RESTORE_MSVC_WARNING()
