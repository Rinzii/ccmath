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
 * \file ccmath/math/basic/min.hpp
 * \ingroup basic
 * \brief Selection of the smaller of two values.
 */

#pragma once

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__min/builtin.hpp"
#include "ccmath/math/basic/__min/kernel.hpp"
#include "ccmath/math/basic/__min/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Selects the smaller of two values of the same type.
	 * \tparam T Type of both arguments and the result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The smaller value or the numeric value if exactly one argument is NaN.
	 */
	template <typename T>
	constexpr T min(const T x, const T y) noexcept
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			if (!_internal::support::is_constant_evaluated())
			{
				return _internal::rt::fmin_rt(x, y);
			}

			const T reference = _internal::gen::min(x, y);
			if constexpr (_internal::builtin::has_constexpr_fmin<T>)
			{
				if (_internal::builtin::can_fold(reference, x, y))
				{
					return _internal::builtin::fmin_ct(x, y);
				}
			}

			return reference;
		}
		else
		{
			return _internal::gen::min(x, y);
		}
	}

	/**
	 * \brief Compares two values after converting them to their common type.
	 * \tparam T Type of x.
	 * \tparam U Type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The smaller value in the common type.
	 */
	template <typename T, typename U>
	constexpr auto min(const T x, const U y) noexcept -> std::common_type_t<T, U>
	{
		// Find the common type of the two arguments
		using shared_type = std::common_type_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return static_cast<shared_type>(min<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y)));
	}

	/**
	 * \brief Selects the smaller of two floating-point values.
	 * \tparam Real Floating-point type of the arguments and result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The smaller value or the numeric value if exactly one argument is NaN.
	 */
	template <typename Real, std::enable_if_t<std::is_floating_point_v<Real>, bool> = true>
	constexpr Real fmin(const Real x, const Real y) noexcept
	{
		return min<Real>(x, y);
	}

	/**
	 * \brief Selects the smaller value after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The minimum in the common floating-point type.
	 */
	template <typename T, typename U, _internal::support::enable_if_arithmetic_t<T, U> = true>
	constexpr auto fmin(const T x, const U y) noexcept -> _internal::support::cmath_result_t<T, U>
	{
		// Find the common type of the two arguments
		using shared_type = _internal::support::cmath_result_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return min<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y));
	}

	/**
	 * \}
	 */

} // namespace ccm
