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

#include "../../../config/abi.hpp"
#include "../../../cpp/cstdint.hpp"
#include "../../../cpp/type_traits.hpp"
#include "../../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../../types/dyadic_float.hpp"
#include "../../../types/sign.hpp"
#include "../../bits.hpp"
#include "../../fenv/fenv_support.hpp"
#include "../../fenv/host_fenv.hpp"
#include "../../type_traits.hpp"
#include "../fp_bits.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp::op
	{
		template <typename OutType, typename InType>
		constexpr cpp::enable_if_t<traits::is_fp_no_wider_v<OutType, InType>, OutType> mul(InType x, InType y)
		{
			using OutFPBits		 = FPBits<OutType>;
			using OutStorageType = typename OutFPBits::storage_type;
			using InFPBits		 = FPBits<InType>;
			using InStorageType	 = typename InFPBits::storage_type;

			// The product of two p-digit numbers is a 2p-digit number.
			using DyadicFloat = types::DyadicFloat<_internal::support::bit_ceil(2 * static_cast<cpp::size_t>(InFPBits::significand_length))>;

			InFPBits x_bits(x);
			InFPBits y_bits(y);

			types::Sign result_sign = x_bits.sign() == y_bits.sign() ? types::Sign::POS : types::Sign::NEG;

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
					if (y_bits.is_zero())
					{
						fenv::report_error(EDOM, CCM_FE_INVALID);
						return OutFPBits::quiet_nan().get_val();
					}

					return OutFPBits::inf(result_sign).get_val();
				}

				if (y_bits.is_inf())
				{
					if (x_bits.is_zero())
					{
						fenv::report_error(EDOM, CCM_FE_INVALID);
						return OutFPBits::quiet_nan().get_val();
					}

					return OutFPBits::inf(result_sign).get_val();
				}

				// Either x or y is zero, and the other one is finite.
				return OutFPBits::zero(result_sign).get_val();
			}

			DyadicFloat xd(x);
			DyadicFloat yd(y);

			types::DyadicFloat<_internal::support::bit_ceil(2 * static_cast<cpp::size_t>(InFPBits::significand_length))> result = types::quick_mul(xd, yd);
			return result.template as<OutType, /*ShouldSignalExceptions=*/true>();
		}
	} // namespace support::fp::op

CCM_END_INTERNAL_NAMESPACE

/// \endcond
