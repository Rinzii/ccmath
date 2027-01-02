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
#include "../../cpp/type_traits.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/multiply_add.hpp"
#include "gamma_tables.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		template <bool Logarithm, typename T>
		[[nodiscard]] constexpr T gamma_central(double x, cpp::uint64_t raw) noexcept
		{
			// The nearest table center keeps the subtraction exact by Sterbenz's lemma.
			constexpr unsigned shift	 = Logarithm ? 49 : 47;
			constexpr cpp::uint64_t step = cpp::uint64_t{1} << shift;
			const auto key				 = (raw + step / 2) & ~(step - 1);
			const auto index			 = static_cast<unsigned>((key - 0x3fe0000000000000ULL) >> shift);
			const double * c			 = Logarithm ? data::LGAMMA[index] : data::TGAMMA[index];
			const double t				 = x - support::fp::FPBits<double>(key).get_val();
			if constexpr (Logarithm)
			{
				if (x == 1 || x == 2)
				{
					return T{0};
				}
			}

			constexpr unsigned count = cpp::is_same_v<T, float> ? 6U : (Logarithm ? 14U : 10U);
			const double z			 = t * t;
			double even				 = c[count];
			double odd				 = c[count + 1];

			for (unsigned j = count; j > 2; j -= 2)
			{
				even = support::multiply_add(z, even, c[j - 2]);
				odd	 = support::multiply_add(z, odd, c[j - 1]);
			}

			const double p	 = support::multiply_add(t, odd, even);
			const double low = support::multiply_add(t, p, c[1]);
			if constexpr (Logarithm)
			{
				const double delta = x - (index < 12 ? 1.0 : 2.0);
				if constexpr (rt::has_native_fma<double> || cpp::is_same_v<T, float>)
				{
					return static_cast<T>(support::multiply_add(c[0], delta, low * delta));
				}
				else
				{
					// The 26-bit coefficient times the 27-bit distance is exact.
					using Bits		   = support::fp::FPBits<double>;
					const double upper = Bits(Bits(delta).uintval() & ~((cpp::uint64_t{1} << 26) - 1)).get_val();
					return static_cast<T>(c[0] * upper + (c[0] * (delta - upper) + low * delta));
				}
			}
			else
			{
				return static_cast<T>(c[0] + low);
			}
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
