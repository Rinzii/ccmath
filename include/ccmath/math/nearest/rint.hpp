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
 * \file ccmath/math/nearest/rint.hpp
 * \ingroup nearest
 * \brief Rounding in the current mode with optional inexact signaling.
 */

#pragma once

#include "ccmath/math/nearest/__rint/policy.hpp"

#include <ccmath/__internal/support/fenv/fenv_support.hpp>
#include <ccmath/__internal/support/fenv/host_fenv.hpp>
#include <ccmath/__internal/support/fenv/rounding_mode.hpp>
#include <ccmath/__internal/support/fp/directional_rounding_utils.hpp>
#include <ccmath/__internal/support/is_constant_evaluated.hpp>
#include <ccmath/math/compare/isinf.hpp>
#include <ccmath/math/compare/isnan.hpp>

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup nearest
	 * \{
	 */

	/**
	 * \brief Rounds to an integer in the current rounding mode and may raise FE_INEXACT.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value to round.
	 * \return The rounded value in floating-point format.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T rint(T num) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::rint_rt(num);
		}

		constexpr auto rounding_mode{_internal::support::fenv::get_rounding_mode()};
		return _internal::support::fp::directional_round(num, rounding_mode);
	}

	/**
	 * \brief Converts an integer to double.
	 * \tparam Integer Integral type of the argument.
	 * \param num Integer value.
	 * \return The value of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double rint(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Single-precision form of ccm::rint.
	 * \param num Value to round.
	 * \return The rounded value as a float.
	 */
	constexpr float rintf(float num) noexcept
	{
		return ccm::rint(num);
	}

	/**
	 * \brief Long double form of ccm::rint.
	 * \param num Value to round.
	 * \return The rounded value as a long double.
	 */
	constexpr long double rintl(long double num) noexcept
	{
		return ccm::rint(num);
	}

	/**
	 * \}
	 */

} // namespace ccm
