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

#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/trig/__sin/builtin.hpp"
#include "ccmath/math/trig/__sin/kernel.hpp"
#include "ccmath/math/trig/__sin/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the sine of an angle in radians.
	 * \tparam T Floating-point type.
	 * \param num Angle in radians.
	 * \return Sine of num.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T sin(T num)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::sin_rt(num);
		}

		if (_internal::support::fp::constant_inexact_subnormal(num))
		{
			return num;
		}

		const T reference = _internal::gen::sin_gen(num);
		if constexpr (_internal::builtin::has_constexpr_sin<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::sin_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the sine of an integral angle value after promotion to double.
	 * \tparam Integer Integral type.
	 * \param num Angle in radians.
	 * \return Sine of num as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double sin(Integer num)
	{
		return ccm::sin<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes the sine of a float angle in radians.
	 * \param num Angle in radians.
	 * \return Sine as float.
	 */
	constexpr float sinf(float num)
	{
		return ccm::sin<float>(num);
	}

	/**
	 * \brief Computes the sine of a long double angle in radians.
	 * \param num Angle in radians.
	 * \return Sine as long double.
	 */
	constexpr long double sinl(long double num)
	{
		return ccm::sin<long double>(num);
	}

} // namespace ccm

/// \ingroup trig
