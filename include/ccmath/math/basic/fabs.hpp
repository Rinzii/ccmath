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

#include "ccmath/__internal/config/type_support.hpp" // IWYU pragma: keep
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/__internal/support/type_traits.hpp" // IWYU pragma: keep
#include "ccmath/__internal/types/int128_types.hpp"	 // IWYU pragma: keep
#include "ccmath/math/basic/__fabs/builtin.hpp"
#include "ccmath/math/basic/__fabs/kernel.hpp"
#include "ccmath/math/basic/__fabs/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the absolute value of a number.
	 * \tparam T Numeric type.
	 * \param num Floating-point or integer value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	template <typename T>
	constexpr auto abs(T num) -> std::enable_if_t<std::is_floating_point_v<T> && std::is_signed_v<T>, T>
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::fabs_rt(num);
		}

		if constexpr (_internal::builtin::has_constexpr_abs<T>)
		{
			return _internal::builtin::abs_ct(num);
		}
		else
		{
			return _internal::gen::abs<T>(num);
		}
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Integer value. Types narrower than int arrive here by integral promotion.
	 * \return The absolute value of num. The behavior is undefined if the result cannot be represented.
	 */
	constexpr int abs(int num)
	{
		return num < 0 ? -num : num;
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Integer value.
	 * \return The absolute value of num. The behavior is undefined if the result cannot be represented.
	 */
	constexpr long abs(long num)
	{
		return num < 0 ? -num : num;
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Integer value.
	 * \return The absolute value of num. The behavior is undefined if the result cannot be represented.
	 */
	constexpr long long abs(long long num)
	{
		return num < 0 ? -num : num;
	}

#ifdef CCM_CONFIG_NONSTANDARD_EXTENSIONS

	/**
	 * \brief Non-standard extension. Returns an unsigned value unchanged where the standard makes the call ill-formed.
	 * \tparam T Unsigned integer type that integral promotion does not convert to int.
	 * \param num Unsigned value.
	 * \return num unchanged.
	 */
	template <typename T>
	constexpr auto abs(T num) -> std::enable_if_t<_internal::support::traits::is_unsigned_integer_v<T> && !std::is_same_v<decltype(+num), int>, T>
	{
		return num;
	}

	#ifdef CCM_TYPES_HAS_INT128

	/**
	 * \brief Non-standard extension. Computes the absolute value of a 128-bit integer.
	 * \param num Integer value.
	 * \return The absolute value of num. The behavior is undefined if the result cannot be represented.
	 */
	constexpr _internal::types::int128_t abs(_internal::types::int128_t num)
	{
		return num < 0 ? -num : num;
	}

	#endif

#endif

	/**
	 * \brief Computes the absolute value of a number.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	template <typename T>
	constexpr auto fabs(T num) -> std::enable_if_t<std::is_floating_point_v<T>, T>
	{
		return ccm::abs<T>(num);
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \tparam Integer Integer type.
	 * \param num Integer value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	template <typename Integer>
	constexpr auto fabs(Integer num) -> std::enable_if_t<std::is_integral_v<Integer>, double>
	{
		return ccm::abs<double>(static_cast<double>(num));
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Floating-point value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	constexpr float fabsf(float num)
	{
		return ccm::abs<float>(num);
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Floating-point value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	constexpr long double fabsl(long double num)
	{
		return ccm::abs<long double>(num);
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Integer value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	constexpr long labs(long num)
	{
		return ccm::abs(num);
	}

	/**
	 * \brief Computes the absolute value of a number.
	 * \param num Integer value.
	 * \return If successful, returns the absolute value of arg (|arg|). The value returned is exact and does not depend on any rounding modes.
	 */
	constexpr long long llabs(long long num)
	{
		return ccm::abs(num);
	}

} // namespace ccm

/// \ingroup basic
