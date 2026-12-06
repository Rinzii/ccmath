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
#include "ccmath/math/fmanip/__nextafter/builtin.hpp"
#include "ccmath/math/fmanip/__nextafter/kernel.hpp"
#include "ccmath/math/fmanip/__nextafter/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Returns the next representable floating-point value from from toward to.
	 * \tparam T Floating-point type.
	 * \param from Starting value.
	 * \param to Direction target.
	 * \return Next representable value after from in the direction of to.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T nextafter(T from, T to) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::nextafter_rt(from, to);
		}

		const T reference = _internal::gen::nextafter_with_errno(from, to);
		if constexpr (_internal::builtin::has_constexpr_nextafter<T>)
		{
			if (_internal::builtin::can_fold(reference, from, to))
			{
				return _internal::builtin::nextafter_ct(from, to);
			}
		}

		return reference;
	}

	/**
	 * \brief Returns the next representable value from from toward to after common-type conversion.
	 * \tparam Arithmetic1 Arithmetic type of from.
	 * \tparam Arithmetic2 Arithmetic type of to.
	 * \param from Starting value.
	 * \param to Direction target.
	 * \return Next representable value in the promoted common type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, std::enable_if_t<std::is_arithmetic_v<Arithmetic1> && std::is_arithmetic_v<Arithmetic2>, bool> = true>
	constexpr auto nextafter(Arithmetic1 from, Arithmetic2 to) noexcept
	{
		return _internal::gen::nextafter_with_errno(from, to);
	}

	/**
	 * \brief Returns the next representable float from from toward to.
	 * \param from Starting value.
	 * \param to Direction target.
	 * \return Next representable float value.
	 */
	constexpr float nextafterf(float from, float to) noexcept
	{
		return ccm::nextafter<float>(from, to);
	}

	/**
	 * \brief Returns the next representable long double from from toward to.
	 * \param from Starting value.
	 * \param to Direction target.
	 * \return Next representable long double value.
	 */
	constexpr long double nextafterl(long double from, long double to) noexcept
	{
		return ccm::nextafter<long double>(from, to);
	}

} // namespace ccm
