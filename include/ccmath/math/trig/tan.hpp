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
#include "ccmath/math/trig/__tan/builtin.hpp"
#include "ccmath/math/trig/__tan/kernel.hpp"
#include "ccmath/math/trig/__tan/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the tangent of an angle in radians.
	 * \tparam T Floating-point type.
	 * \param num Angle in radians.
	 * \return Tangent of num.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T tan(T num)
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::tan_rt(num);
		}

		if (_internal::support::fp::constant_inexact_subnormal(num))
		{
			return num;
		}

		const T reference = _internal::gen::tan_gen(num);
		if constexpr (_internal::builtin::has_constexpr_tan<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::tan_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes the tangent of an integral angle value after promotion to double.
	 * \tparam Integer Integral type.
	 * \param num Angle in radians.
	 * \return Tangent of num as double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double tan(Integer num)
	{
		return ccm::tan<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes the tangent of a float angle in radians.
	 * \param num Angle in radians.
	 * \return Tangent as float.
	 */
	constexpr float tanf(float num)
	{
		return ccm::tan<float>(num);
	}

	/**
	 * \brief Computes the tangent of a long double angle in radians.
	 * \param num Angle in radians.
	 * \return Tangent as long double.
	 */
	constexpr long double tanl(long double num)
	{
		return ccm::tan<long double>(num);
	}

} // namespace ccm

/// \ingroup trig
