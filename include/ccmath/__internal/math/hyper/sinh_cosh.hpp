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

#include "../../../math/expo/__exp/kernel.hpp"
#include "../../../math/expo/__expm1/kernel.hpp"
#include "../../config/abi.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../expo/extended.hpp"
#include "../fmanip/ldexp_impl.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		template <bool Cosh, typename T>
		constexpr T sinh_cosh(T x) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			using Wide = cpp::common_type_t<T, double>;
			const Bits bits(x);
			if (bits.is_nan())
			{
				return support::fp::nan_from_inputs(x);
			}

			if (bits.is_inf())
			{
				return Cosh ? bits.abs().get_val() : x;
			}

			if (bits.is_zero())
			{
				return Cosh ? T(1) : x;
			}

			if (bits.get_exponent() < -(cpp::numeric_limits<T>::digits + 2) / 2)
			{
				return Cosh ? support::fp::round_with_small_correction(T(1), types::Sign::POS) : support::fp::round_with_small_correction(x, bits.sign());
			}

			const Wide a				= bits.abs().get_val();
			const bool negative			= !Cosh && bits.is_neg();
			constexpr Wide direct_limit = Wide(cpp::numeric_limits<T>::max_exponent - 1) * Wide(0.693);
			Wide result{};
			if (a < Wide(1))
			{
				if constexpr (!Cosh && cpp::numeric_limits<T>::digits <= 53)
				{
					// The fit for sinh(x)/x avoids cancellation near zero. See tools/proofs/math/asin_sinh.sollya.
					constexpr Wide c[] = {0x1.5555555555555p-3,
										  0x1.1111111111198p-7,
										  0x1.a01a01a00b9c2p-13,
										  0x1.71de3a5e9b752p-19,
										  0x1.ae645336ffbc5p-26,
										  0x1.612234504ed47p-33,
										  0x1.b260b8b04ded1p-41};
					const Wide z	   = a * a;
					const Wide z2	   = z * z;
					const Wide lo	   = (c[0] + z * c[1]) + z2 * (c[2] + z * c[3]);
					const Wide hi	   = (c[4] + z * c[5]) + z2 * c[6];
					const Wide v	   = x;
					return static_cast<T>(v + (v * z) * (lo + (z2 * z2) * hi));
				}
				else
				{
					const Wide u = gen::expm1_gen<Wide>(a);
					result		 = Cosh ? 1 + (u * u) / (2 * (1 + u)) : (u + u / (1 + u)) / 2;
				}
			}
			else if (a < direct_limit)
			{
				const Wide e = gen::exp_gen(a);

				// Keep the reciprocal positive since replacing -1/e with -(1/e) changes directed rounding.
				const Wide inv = 1 / e;
				result		   = (Cosh ? e + inv : e - inv) / 2;
			}
			else
			{
				// exp(a) can overflow even when exp(a)/2 is representable.
				const auto sign = negative ? types::Sign::NEG : types::Sign::POS;
				if (a > Wide(cpp::numeric_limits<T>::max_exponent))
				{
					return support::fp::overflow_result<T>(sign);
				}

				if constexpr (cpp::numeric_limits<T>::digits > cpp::numeric_limits<float>::digits)
				{
					const int k			 = static_cast<int>(a * static_cast<Wide>(extended::LOG2_E) + Wide{0.5});
					const Wide r		 = (a - k * static_cast<Wide>(extended::LN2_HI)) - k * static_cast<Wide>(extended::LN2_LO);
					const Wide magnitude = gen::exp_gen(r);
					return ldexp_impl(negative ? -magnitude : magnitude, k - 1);
				}
				else
				{
					const Wide e = gen::exp_gen(a / 2);
					if (e / 2 > cpp::numeric_limits<T>::max() / e)
					{
						return support::fp::overflow_result<T>(sign);
					}

					result = (e / 2) * e;
				}
			}

			return static_cast<T>(negative ? -result : result);
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
