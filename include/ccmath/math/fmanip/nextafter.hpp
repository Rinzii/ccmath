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
 * \file ccmath/math/fmanip/nextafter.hpp
 * \ingroup fmanip
 * \brief Adjacent floating-point values in a specified direction.
 */

#pragma once

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__nextafter/builtin.hpp"
#include "ccmath/math/fmanip/__nextafter/kernel.hpp"
#include "ccmath/math/fmanip/__nextafter/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Steps to the adjacent representable value toward a target.
	 * \tparam T Floating-point type of both arguments and the result.
	 * \param from Starting value.
	 * \param to Target that determines the direction.
	 * \return The next value of type T in the given direction. Equal arguments give the target.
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
	 * \brief Steps toward a target after converting both arguments to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the starting value.
	 * \tparam Arithmetic2 Arithmetic type of the target.
	 * \param from Starting value.
	 * \param to Target that determines the direction.
	 * \return The adjacent value in the common floating-point type. Equal arguments give the target.
	 */
	template <typename Arithmetic1, typename Arithmetic2, _internal::support::enable_if_arithmetic_t<Arithmetic1, Arithmetic2> = true>
	constexpr auto nextafter(Arithmetic1 from, Arithmetic2 to) noexcept -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using result_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::nextafter(static_cast<result_type>(from), static_cast<result_type>(to));
	}

	/**
	 * \brief Single-precision form of ccm::nextafter.
	 * \param from Starting value.
	 * \param to Target that determines the direction.
	 * \return The next float in the given direction. Equal arguments give the target.
	 */
	constexpr float nextafterf(float from, float to) noexcept
	{
		return ccm::nextafter<float>(from, to);
	}

	/**
	 * \brief Long double form of ccm::nextafter.
	 * \param from Starting value.
	 * \param to Target that determines the direction.
	 * \return The next long double in the given direction. Equal arguments give the target.
	 */
	constexpr long double nextafterl(long double from, long double to) noexcept
	{
		return ccm::nextafter<long double>(from, to);
	}

	/**
	 * \}
	 */

} // namespace ccm
