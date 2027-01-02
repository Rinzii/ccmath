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
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/unlikely.hpp"
#include "../../support/bits.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		// Repeated doubling can get stuck at zero when subnormals are flushed.
		template <typename T>
		constexpr int subnormal_shift(const support::fp::FPBits<T> & bits) noexcept
		{
			return static_cast<int>(support::fp::FPBits<T>::fraction_length) + 1 - support::bit_width(bits.get_explicit_mantissa());
		}

		template <typename T>
		CCM_ALWAYS_INLINE constexpr T frexp_impl(T x, int & exp) noexcept
		{
			using fp_bits_t = support::fp::FPBits<T>;

			fp_bits_t bits(x);

			if (CCM_UNLIKELY(bits.is_zero()))
			{
				exp = 0;
				return x;
			}

			if (CCM_UNLIKELY(bits.is_inf_or_nan()))
			{
				if constexpr (support::fp::deterministic_math)
				{
					exp = 0;
				}

				return bits.is_nan() ? support::fp::nan_from_inputs(x) : x;
			}

			if (CCM_UNLIKELY(bits.is_subnormal()))
			{
				const int shift = subnormal_shift(bits);
				exp				= 2 - fp_bits_t::exponent_bias - shift;
				return fp_bits_t::create_value(bits.sign(), fp_bits_t::exponent_bias - 1, bits.get_explicit_mantissa() << static_cast<unsigned>(shift))
					.get_val();
			}

			exp = bits.get_exponent() + 1;
			bits.set_biased_exponent(static_cast<typename fp_bits_t::storage_type>(fp_bits_t::exponent_bias - 1));
			return bits.get_val();
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
