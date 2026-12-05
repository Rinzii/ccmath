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
#include "ccmath/math/power/__cbrt/builtin.hpp"
#include "ccmath/math/power/__cbrt/kernel.hpp"
#include "ccmath/math/power/__cbrt/policy.hpp"

#include <type_traits>

namespace ccm
{
	/// \addtogroup power
	/// \{

	/**
	 * \brief Computes the cube root of a floating-point value.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return Cube root of num.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T cbrt(T num) noexcept
	{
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
	 * \brief Computes the cube root of a float.
	 * \param num Floating-point value.
	 * \return Cube root of num as float.
	 */
	constexpr float cbrtf(float num) noexcept
	{
		return ccm::cbrt(num);
	}

	/**
	 * \brief Computes the cube root of a long double.
	 * \param num Floating-point value.
	 * \return Cube root of num as long double.
	 */
	constexpr long double cbrtl(long double num) noexcept
	{
		return ccm::cbrt(num);
	}

	/// \}

} // namespace ccm
