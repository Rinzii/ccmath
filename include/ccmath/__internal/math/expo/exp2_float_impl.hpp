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
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/attributes/never_inline.hpp"
#include "../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../support/bits.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/narrow_eval.hpp"
#include "../../support/fp/range_result.hpp"
#include "exp2_data.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		inline constexpr exp2_data<float> exp2_data_float{};

		[[nodiscard]] CCM_ALWAYS_INLINE constexpr float exp2_reduced(float x) noexcept
		{
			namespace sp						 = support;
			const auto & lookup_table			 = exp2_data_float.tab;
			const auto & polynomial_coefficients = exp2_data_float.poly;
			constexpr auto table_bits			 = exp2_data<float>::table_bits;
			constexpr auto shifted_table_bits	 = exp2_data<float>::shifted_table_bits;

			// The bias has a spacing of 1/32 so the low bits give the table index in every rounding mode.
			constexpr double shift = exp2_data_float.shift_scaled;
			const double input	   = static_cast<double>(x);
			const double biased	   = sp::fp::narrow_eval(input + shift);
			const auto index	   = sp::bit_cast<cpp::uint64_t>(biased);
			const double r		   = input - (biased - shift);
			const auto word		   = lookup_table[index % shifted_table_bits] + (index << (sp::fp::FPBits<double>::fraction_length - table_bits));
			const double scale	   = sp::bit_cast<double>(word);
			const auto & c		   = polynomial_coefficients;
			const double z		   = r * r;
			const double lo		   = (c[0] + r * c[1]);
			const double mid	   = (c[2] + r * c[3]);
			const double hi		   = (c[4] + r * c[5]);
			const double p		   = lo + z * (mid + z * hi);
			return static_cast<float>(scale * (1.0 + r * p));
		}

		inline constexpr auto exp2_tiny = support::fp::FPBits<float>(0x1p-25F).uintval();

		[[nodiscard]] CCM_NEVER_INLINE constexpr float exp2_special(float x) noexcept
		{
			using Bits = support::fp::FPBits<float>;
			const Bits bits(x);
			if (bits.is_nan())
			{
				return support::fp::nan_from_inputs(x);
			}

			if (bits.is_inf())
			{
				return bits.is_neg() ? 0.0F : x;
			}

			// 2^x differs from one by less than 2^-25, the midpoint distance below one.
			if (bits.abs().uintval() < exp2_tiny)
			{
				return bits.is_zero() ? 1.0F : support::fp::round_with_small_correction(1.0F, bits.sign());
			}

			if (x >= 128) // First exponent beyond binary32.
			{
				return support::fp::overflow_result<float>();
			}

			if (x <= -150) // Half the least subnormal at -150.
			{
				return support::fp::underflow_result<float>();
			}

			// Integer powers of two are exact even in the subnormal range.
			if (x < -126 && x != static_cast<float>(static_cast<int>(x)))
			{
				support::fenv::set_errno_if_required(ERANGE);
			}

			return exp2_reduced(x);
		}

		constexpr float exp2_float_impl(float x) noexcept
		{
			using Bits			 = support::fp::FPBits<float>;
			const auto magnitude = Bits(x).abs().uintval();

			if (CCM_UNLIKELY(magnitude - exp2_tiny >= Bits(126.0F).uintval() - exp2_tiny))
			{
				return exp2_special(x);
			}

			return exp2_reduced(x);
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
