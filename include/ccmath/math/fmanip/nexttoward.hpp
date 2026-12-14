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
 * \file ccmath/math/fmanip/nexttoward.hpp
 * \ingroup fmanip
 * \brief Adjacent floating-point values in a direction given as a long double.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__nextafter/kernel.hpp"
#include "ccmath/math/fmanip/__nexttoward/builtin.hpp"
#include "ccmath/math/fmanip/__nexttoward/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Steps toward a long double target in the precision of the starting value.
	 * \tparam T Floating-point type of the argument and result.
	 * \param from Starting value.
	 * \param to Long double target that determines the direction.
	 * \return The next value of type T in the given direction. Equal arguments give the target.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T nexttoward(T from, long double to) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::nexttoward_rt(from, to);
		}

		const T reference = _internal::gen::nextafter_with_errno(from, to);
		if constexpr (_internal::builtin::has_constexpr_nexttoward<T>)
		{
			if (_internal::builtin::can_fold(reference, from, to))
			{
				return _internal::builtin::nexttoward_ct(from, to);
			}
		}

		return reference;
	}

	/**
	 * \brief Steps toward a long double target after converting the starting integer to double.
	 * \tparam Integer Integer type of the input.
	 * \param from Starting value.
	 * \param to Long double target that determines the direction.
	 * \return The next double in the given direction. Equal arguments give the target.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double nexttoward(Integer from, long double to) noexcept
	{
		return ccm::nexttoward(static_cast<double>(from), to);
	}

	/**
	 * \brief Single-precision form of ccm::nexttoward.
	 * \param from Starting value.
	 * \param to Long double target that determines the direction.
	 * \return The next float in the given direction. Equal arguments give the target.
	 */
	constexpr float nexttowardf(float from, long double to) noexcept
	{
		return _internal::gen::nextafter_with_errno(from, to);
	}

	/**
	 * \brief Long double form of ccm::nexttoward.
	 * \param from Starting value.
	 * \param to Long double target that determines the direction.
	 * \return The next long double in the given direction. Equal arguments give the target.
	 */
	constexpr long double nexttowardl(long double from, long double to) noexcept
	{
		return _internal::gen::nextafter_with_errno(from, to);
	}

	/**
	 * \}
	 */

} // namespace ccm
