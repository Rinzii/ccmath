/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code was borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../../../math/basic/__max/kernel.hpp"
#include "../../../../math/basic/__min/kernel.hpp"
#include "../../../config/abi.hpp"
#include "../../../cpp/cstdint.hpp"
#include "../../../cpp/type_traits.hpp"
#include "../../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../../types/dyadic_float.hpp"
#include "../../../types/sign.hpp"
#include "../../bits.hpp"
#include "../../fenv/fenv_support.hpp"
#include "../../fenv/host_fenv.hpp"
#include "../../fenv/rounding_mode.hpp"
#include "../../is_constant_evaluated.hpp"
#include "../../type_traits.hpp"
#include "../cast.hpp"
#include "../fp_bits.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp::op
	{
		template <bool IsSub, typename OutType, typename InType>
		constexpr cpp::enable_if_t<traits::is_fp_no_wider_v<OutType, InType>, OutType>
		add_or_sub(InType x, InType y) noexcept // NOLINT(readability-function-cognitive-complexity)
		{
			using OutFPBits		 = FPBits<OutType>;
			using OutStorageType = typename OutFPBits::storage_type;
			using InFPBits		 = FPBits<InType>;
			using InStorageType	 = typename InFPBits::storage_type;

			constexpr int guard_bits_length		 = 3;
			constexpr int result_fraction_length = InFPBits::fraction_length + guard_bits_length;
			constexpr int result_mantissa_length = result_fraction_length + 1;

			using DyadicFloat = types::DyadicFloat<bit_ceil(static_cast<cpp::size_t>(result_mantissa_length))>;

			InFPBits x_bits(x);
			InFPBits y_bits(y);

			const auto y_sign			  = y_bits.is_neg() != IsSub ? types::Sign::NEG : types::Sign::POS;
			const bool is_effectively_add = x_bits.sign() == y_sign;

			if (CCM_UNLIKELY(x_bits.is_inf_or_nan() || y_bits.is_inf_or_nan() || x_bits.is_zero() || y_bits.is_zero()))
			{
				if (x_bits.is_nan() || y_bits.is_nan())
				{
					if (x_bits.is_signaling_nan() || y_bits.is_signaling_nan())
					{
						fenv::raise_except_if_required(CCM_FE_INVALID);
					}

					if (x_bits.is_quiet_nan())
					{
						InStorageType x_payload = x_bits.get_mantissa();
						x_payload >>= InFPBits::fraction_length - OutFPBits::fraction_length;
						return OutFPBits::quiet_nan(x_bits.sign(), static_cast<OutStorageType>(x_payload)).get_val();
					}

					if (y_bits.is_quiet_nan())
					{
						InStorageType y_payload = y_bits.get_mantissa();
						y_payload >>= InFPBits::fraction_length - OutFPBits::fraction_length;
						return OutFPBits::quiet_nan(y_bits.sign(), static_cast<OutStorageType>(y_payload)).get_val();
					}

					return OutFPBits::quiet_nan().get_val();
				}

				if (x_bits.is_inf())
				{
					if (y_bits.is_inf())
					{
						if (!is_effectively_add)
						{
							fenv::raise_except_if_required(CCM_FE_INVALID);
							return OutFPBits::quiet_nan().get_val();
						}

						return OutFPBits::inf(x_bits.sign()).get_val();
					}

					return OutFPBits::inf(x_bits.sign()).get_val();
				}

				if (y_bits.is_inf())
				{
					return OutFPBits::inf(y_sign).get_val();
				}

				if (x_bits.is_zero())
				{
					if (y_bits.is_zero())
					{
						if (is_effectively_add)
						{
							return OutFPBits::zero(x_bits.sign()).get_val();
						}

						switch (fenv::get_rounding_mode())
						{
						case CCM_FE_DOWNWARD: return OutFPBits::zero(types::Sign::NEG).get_val();
						default				: return OutFPBits::zero(types::Sign::POS).get_val();
						}
					}

					if (is_constant_evaluated())
					{
						return cast<OutType>(IsSub ? -y : y);
					}

					// Keep y in InType until negation to avoid double rounding in Clang.
					volatile InType tmp = y;
					if constexpr (IsSub)
					{
						tmp = -tmp;
					}

					return static_cast<OutType>(tmp);
				}

				return cast<OutType>(x);
			}

			InType x_abs = x_bits.abs().get_val();
			InType y_abs = y_bits.abs().get_val();

			if (x_abs == y_abs && !is_effectively_add)
			{
				switch (fenv::get_rounding_mode())
				{
				case CCM_FE_DOWNWARD: return OutFPBits::zero(types::Sign::NEG).get_val();
				default				: return OutFPBits::zero(types::Sign::POS).get_val();
				}
			}

			const auto result_sign = x_abs < y_abs ? y_sign : x_bits.sign();

			InFPBits max_bits(gen::max(x_abs, y_abs));
			InFPBits min_bits(gen::min(x_abs, y_abs));

			InStorageType result_mant{};

			if (max_bits.is_subnormal())
			{
				// min_bits must be subnormal too.

				if (is_effectively_add)
				{
					result_mant = max_bits.get_mantissa() + min_bits.get_mantissa();
				}
				else
				{
					result_mant = max_bits.get_mantissa() - min_bits.get_mantissa();
				}

				result_mant <<= guard_bits_length;
			}
			else
			{
				InStorageType max_mant = max_bits.get_explicit_mantissa() << guard_bits_length;
				InStorageType min_mant = min_bits.get_explicit_mantissa() << guard_bits_length;
				int alignment		   = max_bits.get_explicit_exponent() - min_bits.get_explicit_exponent();

				InStorageType aligned_min_mant = min_mant >> gen::min(alignment, result_mantissa_length);
				bool aligned_min_mant_sticky   = false;

				if (alignment <= 3)
				{
					aligned_min_mant_sticky = false;
				}
				else if (alignment <= InFPBits::fraction_length + 3)
				{
					aligned_min_mant_sticky = (min_mant << (InFPBits::storage_length - alignment)) != 0;
				}
				else
				{
					aligned_min_mant_sticky = true;
				}

				const auto min_mant_sticky = static_cast<InStorageType>(aligned_min_mant_sticky);

				if (is_effectively_add)
				{
					result_mant = max_mant + (aligned_min_mant | min_mant_sticky);
				}
				else
				{
					result_mant = max_mant - (aligned_min_mant | min_mant_sticky);
				}
			}

			int result_exp = max_bits.get_explicit_exponent() - result_fraction_length;
			DyadicFloat result(result_sign, result_exp, result_mant);
			return result.template as<OutType, /*ShouldSignalExceptions=*/true>();
		}
	} // namespace support::fp::op

CCM_END_INTERNAL_NAMESPACE

/// \endcond
