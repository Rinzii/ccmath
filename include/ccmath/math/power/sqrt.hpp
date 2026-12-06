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

#include "ccmath/__internal/support/fenv/fenv_support.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/power/__sqrt/builtin.hpp"
#include "ccmath/math/power/__sqrt/kernel.hpp"
#include "ccmath/math/power/__sqrt/policy.hpp"

#include <type_traits>

namespace ccm
{
	/// \addtogroup power
	/// \{

	/**
	 * \brief Calculates the square root of a number.
	 * \tparam T Floating-point type.
	 * \param num Value whose square root is requested.
	 * \return The square root of \p num on success.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T sqrt(T num)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::sqrt_rt<T>(num);
		}

		if (num < T(0))
		{
			_internal::support::fenv::set_errno_if_required(EDOM);
		}

		const T reference = _internal::gen::sqrt_gen<T>(num);
		if constexpr (_internal::builtin::has_constexpr_sqrt<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::sqrt_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Calculates the square root of a number.
	 * \tparam Integer Non-floating-point type convertible to double by explicit cast.
	 * \param num Value converted to double before taking the square root.
	 * \return The result of the double overload.
	 */
	template <typename Integer, std::enable_if_t<!std::is_floating_point_v<Integer>, bool> = true>
	constexpr double sqrt(Integer num)
	{
		return ccm::sqrt<double>(static_cast<double>(num));
	}

	/**
	 * \brief Calculates the square root of a number.
	 * \param num Floating-point number.
	 * \return If no errors occur, square root of num (√num), is returned.
	 */
	constexpr float sqrtf(float num)
	{
		return ccm::sqrt<float>(num);
	}

	/**
	 * \brief Calculates the square root of a number.
	 * \param num Floating-point number.
	 * \return If no errors occur, square root of num (√num), is returned.
	 */
	constexpr long double sqrtl(long double num)
	{
		return ccm::sqrt<long double>(num);
	}

	/// \}

} // namespace ccm
