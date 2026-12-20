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
 * \file ccmath/math/power/cbrt.hpp
 * \ingroup power
 * \brief Real cube roots of floating-point numbers and integers.
 */

#pragma once

#include "../../__internal/support/fp/range_result.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__cbrt/builtin.hpp"
#include "__cbrt/kernel.hpp"
#include "__cbrt/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup power
	 * \{
	 */

	/**
	 * \brief Computes the real cube root of a floating-point value.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Value whose cube root is requested.
	 * \return The cube root of num with the sign of num.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T cbrt(T num) noexcept
	{
		if (_internal::support::fp::is_deterministic_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::cbrt_rt<T>(num);
		}

		const T reference = _internal::gen::cbrt_gen<T>(num);
		if constexpr (_internal::builtin::has_constexpr_cbrt<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::cbrt_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Computes a cube root after conversion to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer radicand.
	 * \return The real cube root of num as a double.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double cbrt(Integer num) noexcept
	{
		return ccm::cbrt(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::cbrt.
	 * \param num Value whose cube root is requested.
	 * \return The real cube root of num as a float.
	 */
	constexpr float cbrtf(float num) noexcept
	{
		return ccm::cbrt(num);
	}

	/**
	 * \brief Long double form of ccm::cbrt.
	 * \param num Value whose cube root is requested.
	 * \return The real cube root of num as a long double.
	 */
	constexpr long double cbrtl(long double num) noexcept
	{
		return ccm::cbrt(num);
	}

	/**
	 * \}
	 */

} // namespace ccm
