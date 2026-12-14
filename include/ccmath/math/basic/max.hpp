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
 * \file ccmath/math/basic/max.hpp
 * \ingroup basic
 * \brief Selection of the larger of two values.
 */

#pragma once

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__max/builtin.hpp"
#include "ccmath/math/basic/__max/kernel.hpp"
#include "ccmath/math/basic/__max/policy.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Selects the larger of two values of the same type.
	 * \tparam T Type of both arguments and the result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The larger value or the numeric value if exactly one argument is NaN.
	 */
	template <typename T>
	constexpr T max(T x, T y) noexcept
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			if (!_internal::support::is_constant_evaluated())
			{
				return _internal::rt::fmax_rt(x, y);
			}

			const T reference = _internal::gen::max(x, y);
			if constexpr (_internal::builtin::has_constexpr_fmax<T>)
			{
				if (_internal::builtin::can_fold(reference, x, y))
				{
					return _internal::builtin::fmax_ct(x, y);
				}
			}

			return reference;
		}
		else
		{
			return _internal::gen::max(x, y);
		}
	}

	/**
	 * \brief Compares two values after converting them to their common type.
	 * \tparam T Type of x.
	 * \tparam U Type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The larger value in the common type.
	 */
	template <typename T, typename U>
	constexpr auto max(T x, U y) noexcept -> std::common_type_t<T, U>
	{
		// Find the common type of the two arguments
		using shared_type = std::common_type_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return static_cast<shared_type>(max(static_cast<shared_type>(x), static_cast<shared_type>(y)));
	}

	/**
	 * \brief Selects the larger of two floating-point values.
	 * \tparam T Floating-point type of both arguments and the result.
	 * \param x First value.
	 * \param y Second value.
	 * \return The larger value or the numeric value if exactly one argument is NaN.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T fmax(T x, T y) noexcept
	{
		return max<T>(x, y);
	}

	/**
	 * \brief Selects the larger value after conversion to a common floating-point type.
	 * \tparam T Arithmetic type of x.
	 * \tparam U Arithmetic type of y.
	 * \param x First value.
	 * \param y Second value.
	 * \return The maximum in the common floating-point type.
	 */
	template <typename T, typename U, _internal::support::enable_if_arithmetic_t<T, U> = true>
	constexpr auto fmax(T x, U y) noexcept -> _internal::support::cmath_result_t<T, U>
	{
		// Find the common type of the two arguments
		using shared_type = _internal::support::cmath_result_t<T, U>;

		// Then cast the arguments to the common type and call the single argument version
		return max<shared_type>(static_cast<shared_type>(x), static_cast<shared_type>(y));
	}

	/**
	 * \brief Single-precision form of ccm::fmax.
	 * \param x First value.
	 * \param y Second value.
	 * \return The maximum as a float.
	 */
	constexpr float fmaxf(float x, float y) noexcept
	{
		return fmax<float>(x, y);
	}

	/**
	 * \brief Long double form of ccm::fmax.
	 * \param x First value.
	 * \param y Second value.
	 * \return The maximum as a long double.
	 */
	constexpr long double fmaxl(long double x, long double y) noexcept
	{
		return fmax<long double>(x, y);
	}

	/**
	 * \}
	 */

} // namespace ccm
