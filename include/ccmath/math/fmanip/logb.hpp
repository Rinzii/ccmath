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
 * \file ccmath/math/fmanip/logb.hpp
 * \ingroup fmanip
 * \brief Binary exponents as floating-point values.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__logb/builtin.hpp"
#include "ccmath/math/fmanip/__logb/kernel.hpp"
#include "ccmath/math/fmanip/__logb/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Extracts the binary exponent as a floating-point value.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to decompose.
	 * \return For finite nonzero num, the unbiased exponent in the same type as num.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T logb(T num) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::logb_rt(num);
		}

		const T reference = _internal::gen::logb_gen(num);
		if constexpr (_internal::builtin::has_constexpr_logb<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::logb_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Extracts the binary exponent after converting an integer to double.
	 * \tparam Integer Integer type of the input.
	 * \param num Integer to decompose.
	 * \return The exponent of the converted value as a double or negative infinity for zero.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double logb(Integer num) noexcept
	{
		return ccm::logb(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::logb.
	 * \param num Value to decompose.
	 * \return For finite nonzero num, the unbiased exponent as a float.
	 */
	constexpr float logbf(float num) noexcept
	{
		return logb(num);
	}

	/**
	 * \brief Long double form of ccm::logb.
	 * \param num Value to decompose.
	 * \return For finite nonzero num, the unbiased exponent as a long double.
	 */
	constexpr long double logbl(long double num) noexcept
	{
		return logb(num);
	}

	/**
	 * \}
	 */

} // namespace ccm
