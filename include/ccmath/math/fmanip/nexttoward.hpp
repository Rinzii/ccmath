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
#include "ccmath/math/fmanip/__nextafter/kernel.hpp"
#include "ccmath/math/fmanip/__nexttoward/builtin.hpp"
#include "ccmath/math/fmanip/__nexttoward/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Returns the next representable value from from toward to using long double direction precision.
	 * \tparam T Floating-point type for the return value and first argument.
	 * \param from Starting value.
	 * \param to Direction target as long double.
	 * \return Next representable value after from toward to.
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
	 * \brief Integer overload for stepping toward a long double target.
	 * \tparam Integer Integral type.
	 * \param from Starting integer value.
	 * \param to Direction target as long double.
	 * \return Next representable double value after converting from to floating-point.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double nexttoward(Integer from, long double to) noexcept
	{
		return _internal::gen::nextafter_with_errno(from, to);
	}

	/**
	 * \brief Returns the next representable float from from toward to.
	 * \param from Starting value.
	 * \param to Direction target as long double.
	 * \return Next representable float value.
	 */
	constexpr float nexttowardf(float from, long double to) noexcept
	{
		return _internal::gen::nextafter_with_errno(from, to);
	}

	/**
	 * \brief Returns the next representable long double from from toward to.
	 * \param from Starting value.
	 * \param to Direction target as long double.
	 * \return Next representable long double value.
	 */
	constexpr long double nexttowardl(long double from, long double to) noexcept
	{
		return _internal::gen::nextafter_with_errno(from, to);
	}

} // namespace ccm
