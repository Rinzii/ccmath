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

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__fdim/kernel.hpp"
#include "__fdim/policy.hpp"

CCM_BEGIN_NAMESPACE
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
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T fdim(T x, T y)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::fdim_rt(x, y);
		}

		return _internal::gen::fdim(x, y);
	}

	/**
	 * \brief Computes the positive difference after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x Value to subtract from.
	 * \param y Value to subtract.
	 * \return The positive difference in the common floating-point type.
	 */
	template <typename T, typename U, typename = _internal::support::enable_if_mixed_arithmetic_t<T, U>>
	constexpr auto fdim(T x, U y)
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::fdim<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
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

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T fdim(T x, T y)
	{
		return ccm::fdim<T>(x, y);
	}
#endif

CCM_END_NAMESPACE
