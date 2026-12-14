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
 * \file ccmath/math/basic/fabs.hpp
 * \ingroup basic
 * \brief Absolute values of floating-point numbers and integers.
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
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Computes the absolute value of a floating-point number.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Floating-point value.
	 * \return The magnitude of num, with either signed zero mapped to +0.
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
	 * \brief Computes the absolute value of an int.
	 * \param num Integer value after any integral promotion.
	 * \return The magnitude of num. The behavior is undefined if it does not fit in int.
	 */
	constexpr int abs(int num)
	{
		return num < 0 ? -num : num;
	}

	/**
	 * \brief Computes the absolute value of a long.
	 * \param num Integer value.
	 * \return The magnitude of num. The behavior is undefined if it does not fit in long.
	 */
	constexpr long abs(long num)
	{
		return num < 0 ? -num : num;
	}

	/**
	 * \brief Computes the absolute value of a long long.
	 * \param num Integer value.
	 * \return The magnitude of num. The behavior is undefined if it does not fit in long long.
	 */
	constexpr long long abs(long long num)
	{
		return num < 0 ? -num : num;
	}

#ifdef CCM_CONFIG_NONSTANDARD_EXTENSIONS

	/**
	 * \brief Accepts unsigned integers when nonstandard extensions are enabled.
	 * \tparam Unsigned Unsigned integer type that does not promote to int.
	 * \param num Unsigned value.
	 * \return The value of num unchanged.
	 */
	template <typename Unsigned>
	constexpr auto abs(Unsigned num)
		-> std::enable_if_t<_internal::support::traits::is_unsigned_integer_v<Unsigned> && !std::is_same_v<decltype(+num), int>, Unsigned>
	{
		return num;
	}

	#ifdef CCM_TYPES_HAS_INT128

	/**
	 * \brief Computes the absolute value of a signed 128-bit integer when supported.
	 * \param num Integer value.
	 * \return The magnitude of num. The behavior is undefined if it does not fit in the signed type.
	 */
	constexpr _internal::types::int128_t abs(_internal::types::int128_t num)
	{
		return num < 0 ? -num : num;
	}

	#endif

#endif

	/**
	 * \brief Computes the absolute value of a floating-point number.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Floating-point value.
	 * \return The magnitude of num in the original type.
	 */
	template <typename T>
	constexpr auto fabs(T num) -> std::enable_if_t<std::is_floating_point_v<T>, T>
	{
		return ccm::abs<T>(num);
	}

	/**
	 * \brief Converts an integer to double before taking its absolute value.
	 * \tparam Integer Type of the integer argument.
	 * \param num Integer value.
	 * \return The magnitude of the converted value as a double.
	 */
	template <typename Integer>
	constexpr auto fabs(Integer num) -> std::enable_if_t<std::is_integral_v<Integer>, double>
	{
		return ccm::abs<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::fabs.
	 * \param num Floating-point value.
	 * \return The magnitude of num as a float.
	 */
	constexpr float fabsf(float num)
	{
		return ccm::abs<float>(num);
	}

	/**
	 * \brief Long double form of ccm::fabs.
	 * \param num Floating-point value.
	 * \return The magnitude of num as a long double.
	 */
	constexpr long double fabsl(long double num)
	{
		return ccm::abs<long double>(num);
	}

	/**
	 * \brief Long integer form of ccm::abs.
	 * \param num Integer value.
	 * \return The magnitude of num. The behavior is undefined if it does not fit in long.
	 */
	constexpr long labs(long num)
	{
		return ccm::abs(num);
	}

	/**
	 * \brief Long long integer form of ccm::abs.
	 * \param num Integer value.
	 * \return The magnitude of num. The behavior is undefined if it does not fit in long long.
	 */
	constexpr long long llabs(long long num)
	{
		return ccm::abs(num);
	}

	/**
	 * \}
	 */

} // namespace ccm
