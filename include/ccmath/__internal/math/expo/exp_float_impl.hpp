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

#include "ccmath/__internal/math/expo/exp_double_impl.hpp"
#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/helpers/exp_helpers.hpp"
#include "ccmath/__internal/types/dyadic_float.hpp"
#include "ccmath/__internal/types/fp_types.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/expo/__exp/exp_data.hpp"

#include <cstdint>
#include <limits>

// TODO: Replace with more modern implementation.

CCM_DISABLE_MSVC_WARNING(4056)

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	constexpr auto internal_exp_data_flt = _internal::exp_data<float>();
	constexpr auto exp_inv_ln2_N_flt	 = internal_exp_data_flt.invln2_scaled;
	constexpr auto exp_shift_flt		 = internal_exp_data_flt.shift;
	constexpr auto exp_tab_flt			 = internal_exp_data_flt.tab;
	constexpr auto exp_poly_scaled_flt	 = internal_exp_data_flt.poly_scaled;
	constexpr auto k_exp_table_n_flt	 = (1 << _internal::k_exp_table_bits_flt);

	constexpr float exp_float_impl(float x)
	{
		float special{};
		if (support::is_constant_evaluated() && support::helpers::constant_exp_special<false>(x, special))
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

		const auto x_dbl_t			= static_cast<ccm::double_t>(x);
		const std::uint32_t abs_top = support::top12_bits_of_float(x) & 0x7ff;

		if (CCM_UNLIKELY(abs_top >= support::top12_bits_of_float(88.0F)))
		{
			// |x| >= 88 or x is nan.
			if (support::float_to_uint32(x) == support::float_to_uint32(-std::numeric_limits<float>::infinity()))
			{
				return 0.0F;
			}

			if (abs_top >= support::top12_bits_of_float(std::numeric_limits<float>::infinity()))
			{
				return x + x;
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
		scaled_input = exp_inv_ln2_N_flt * x_dbl_t;

		/*
		 * Round and convert z to int, the result is in [-150*N, 128*N] and
		 * ideally ties-to-even rule is used, otherwise the magnitude of r
		 * can be bigger which gives larger approximation error.
		 */
		expo	   = support::helpers::narrow_eval(scaled_input + exp_shift_flt); // Must be double
		expo_int64 = support::double_to_uint64(expo);
		expo -= exp_shift_flt;
		rem = scaled_input - expo;

		// exp(x) = 2^(k/N) * 2^(r/N) ~= s * (C0*r^3 + C1*r^2 + C2*r + 1)
		tmp = static_cast<std::uint64_t>(exp_tab_flt.at(expo_int64 % k_exp_table_n_flt));
		tmp += (expo_int64 << (52 - k_exp_table_bits_flt));
		scale		 = support::uint64_to_double(tmp);
		scaled_input = exp_poly_scaled_flt.at(0) * rem + exp_poly_scaled_flt.at(1);
		remSqr		 = rem * rem;
		result		 = exp_poly_scaled_flt.at(2) * rem + 1.0F;
		result		 = scaled_input * remSqr + result;
		result		 = scale * result;

		return static_cast<float>(result);
	}

	constexpr float expm1_series(float x)
	{
		const float x2 = x * x;
		return x + x2 * (0.5F + x * (0.16666666666666666F + x * (0.041666666666666664F + x * (0.0083333333333333333F + x * 0.0013888888888888889F))));
	}

	constexpr float expm1_float_first_unsaturated = -0x1.154244p+4F;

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

		const auto x_dbl_t			= static_cast<ccm::double_t>(x);
		const std::uint32_t abs_top = support::top12_bits_of_float(x) & 0x7ff;

		if (CCM_UNLIKELY(abs_top >= support::top12_bits_of_float(88.0F)))
		{
			if (support::float_to_uint32(x) == support::float_to_uint32(-std::numeric_limits<float>::infinity()))
			{
				return -1.0F;
			}

			if (abs_top >= support::top12_bits_of_float(std::numeric_limits<float>::infinity()))
			{
				return x + x;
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

		scaled_input = exp_inv_ln2_N_flt * x_dbl_t;
		expo		 = support::helpers::narrow_eval(scaled_input + exp_shift_flt);
		expo_int64	 = support::double_to_uint64(expo);
		expo -= exp_shift_flt;
		rem = scaled_input - expo;

		tmp = static_cast<std::uint64_t>(exp_tab_flt.at(expo_int64 % k_exp_table_n_flt));
		tmp += (expo_int64 << (52 - k_exp_table_bits_flt));
		scale		 = support::uint64_to_double(tmp);
		scaled_input = exp_poly_scaled_flt.at(0) * rem + exp_poly_scaled_flt.at(1);
		remSqr		 = rem * rem;
		result		 = exp_poly_scaled_flt.at(2) * rem + 1.0F;
		result		 = scaled_input * remSqr + result;

		return static_cast<float>(scale * result - 1.0);
	}

	constexpr float expm1_float_impl(float x)
	{
		float special{};
		if (support::is_constant_evaluated() && support::helpers::constant_exp_special<true>(x, special))
		{
			return special;
		}

		if (x == 0.0F)
		{
			return x;
		}

		if (support::fp::FPBits<float>(x).abs().uintval() <= support::fp::FPBits<float>(0x1p-25F).uintval())
		{
			return support::fp::round_with_small_correction(x, types::Sign::POS);
		}

		if (CCM_UNLIKELY(gen::isnan_gen(x)))
		{
			return std::numeric_limits<float>::quiet_NaN();
		}

		if (x == std::numeric_limits<float>::infinity())
		{
			return std::numeric_limits<float>::infinity();
		}

		if (x == -std::numeric_limits<float>::infinity())
		{
			return -1.0F;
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

		if (x > 0.0625F || x < -0.0625F)
		{
			const float t = expm1_series(x * 0.5F);
			return t * (t + 2.0F);
		}

		return expm1_series(x);
	}

} // namespace ccm::_internal::impl

/// \endcond

CCM_RESTORE_MSVC_WARNING()
