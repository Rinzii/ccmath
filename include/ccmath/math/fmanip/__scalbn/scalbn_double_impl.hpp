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

#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/types/fp_types.hpp"
#include "../../basic/__max/kernel.hpp"
#include "../../basic/__min/kernel.hpp"

#include <cstdint> // IWYU pragma: keep

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{
		constexpr double scalbn_double_impl(double arg, int exp) noexcept
		{
			ccm::double_t tmp = arg;

			if (exp > 1023)
			{
				tmp *= 0x1p1023;
				exp -= 1023;
				if (exp > 1023)
				{
					tmp *= 0x1p1023;
					exp -= 1023;
					exp = gen::min(exp, 1023);
				}
			}
			else if (exp < -1022)
			{
				tmp *= 0x1p-1022 * 0x1p53;
				exp += 1022 - 53;
				if (exp < -1022)
				{
					tmp *= 0x1p-1022 * 0x1p53;
					exp += 1022 - 53;
					exp = gen::max(exp, -1022);
				}
			}

			const std::uint64_t bits = support::bit_cast<std::uint64_t>(1023 + static_cast<std::uint64_t>(exp)) << 52;
			arg						 = tmp * support::bit_cast<double>(bits);

			return arg;
		}
	} // namespace impl

	constexpr double scalbn_double(double arg, int exp) noexcept
	{
		return impl::scalbn_double_impl(arg, exp);
	}

	constexpr double scalbn_double(double arg, long exp) noexcept
	{
		return impl::scalbn_double_impl(arg, static_cast<int>(exp));
	}

} // namespace ccm::_internal

/// \endcond
