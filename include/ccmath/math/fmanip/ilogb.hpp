/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/math/fmanip/ilogb.hpp
 * \ingroup fmanip
 * \brief Binary exponents as integers.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__ilogb/builtin.hpp"
#include "ccmath/math/fmanip/__ilogb/kernel.hpp"
#include "ccmath/math/fmanip/__ilogb/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Extracts the binary exponent as an integer.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to decompose.
	 * \return For finite nonzero num, the unbiased exponent as an int.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr int ilogb(T num) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::ilogb_rt(num);
		}

		if constexpr (_internal::builtin::has_constexpr_ilogb<T>)
		{
			if (_internal::builtin::is_finite_argument(num) && num != static_cast<T>(0))
			{
				return _internal::builtin::ilogb_ct(num);
			}
		}

		return _internal::gen::ilogb_gen(num);
	}

	/**
	 * \brief Extracts the binary exponent after converting an integer to double.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to decompose.
	 * \return The exponent of the converted value as an int or \c FP_ILOGB0 for zero.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr int ilogb(Integer num) noexcept
	{
		return ccm::ilogb(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::ilogb.
	 * \param num Value to decompose.
	 * \return For finite nonzero num, the unbiased exponent as an int.
	 */
	constexpr int ilogbf(float num) noexcept
	{
		return ilogb(num);
	}

	/**
	 * \brief Long double form of ccm::ilogb.
	 * \param num Value to decompose.
	 * \return For finite nonzero num, the unbiased exponent as an int.
	 */
	constexpr int ilogbl(long double num) noexcept
	{
		return ilogb(num);
	}

	/**
	 * \}
	 */

} // namespace ccm
