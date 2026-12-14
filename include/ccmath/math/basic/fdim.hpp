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
 * \file ccmath/math/basic/fdim.hpp
 * \ingroup basic
 * \brief Positive differences of floating-point numbers and integers.
 */

#pragma once

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__fdim/builtin.hpp"
#include "ccmath/math/basic/__fdim/kernel.hpp"
#include "ccmath/math/basic/__fdim/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Computes the positive difference between two floating-point values.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param x Value to subtract from.
	 * \param y Value to subtract.
	 * \return The difference x - y if x exceeds y, +0 otherwise, or NaN if either argument is NaN.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T fdim(T x, T y)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::fdim_rt(x, y);
		}

		const T reference = _internal::gen::fdim(x, y);
		if constexpr (_internal::builtin::has_constexpr_fdim<T>)
		{
			if (_internal::builtin::can_fold(reference, x, y))
			{
				return _internal::builtin::fdim_ct(x, y);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the positive difference after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x Value to subtract from.
	 * \param y Value to subtract.
	 * \return The positive difference in the common floating-point type.
	 */
	template <typename T, typename U, _internal::support::enable_if_arithmetic_t<T, U> = true>
	constexpr auto fdim(T x, U y) -> _internal::support::cmath_result_t<T, U>
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::fdim<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y));
	}

	/**
	 * \brief Single-precision form of ccm::fdim.
	 * \param x Value to subtract from.
	 * \param y Value to subtract.
	 * \return The positive difference as a float.
	 */
	constexpr float fdimf(float x, float y)
	{
		return ccm::fdim<float>(x, y);
	}

	/**
	 * \brief Long double form of ccm::fdim.
	 * \param x Value to subtract from.
	 * \param y Value to subtract.
	 * \return The positive difference as a long double.
	 */
	constexpr long double fdiml(long double x, long double y)
	{
		return ccm::fdim<long double>(x, y);
	}

	/**
	 * \}
	 */

} // namespace ccm
