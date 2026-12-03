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

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/nearest/__floor/builtin.hpp"
#include "ccmath/math/nearest/__floor/kernel.hpp"
#include "ccmath/math/nearest/__floor/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the largest integer value not greater than num.
	 * \tparam T The type of the number.
	 * \param num A floating-point or integer value.
	 * \return If no errors occur, the largest integer value not greater than num, that is ⌊num⌋, is returned.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T floor(T num) noexcept
	{
		if constexpr (_internal::builtin::has_constexpr_floor<T>)
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::builtin::floor_ct(num);
			}
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::floor_rt(num);
		}

		return _internal::gen::floor_gen(num);
	}

	/**
	 * \brief Computes the largest integer value not greater than num.
	 * \param num A integer value.
	 * \return If no errors occur, the largest integer value not greater than num, that is ⌊num⌋, is returned.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double floor(Integer num) noexcept
	{
		return static_cast<double>(num); // All integers already have a floor value. Just cast to double and return.
	}

	/**
	 * \brief Computes the largest integer value not greater than num.
	 * \param num A floating-point value.
	 * \return If no errors occur, the largest integer value not greater than num, that is ⌊num⌋, is returned.
	 */
	constexpr float floorf(float num) noexcept
	{
		return ccm::floor<float>(num);
	}

	/**
	 * \brief Computes the largest integer value not greater than num.
	 * \param num A floating-point value.
	 * \return If no errors occur, the largest integer value not greater than num, that is ⌊num⌋, is returned.
	 */
	constexpr long double floorl(long double num) noexcept
	{
		return ccm::floor<long double>(num);
	}

} // namespace ccm

/// \ingroup nearest
