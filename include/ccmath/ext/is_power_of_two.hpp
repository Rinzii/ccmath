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
 * \file ccmath/ext/is_power_of_two.hpp
 * \ingroup ext
 * \brief Power-of-two tests for signed and unsigned integers.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/bits.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Tests whether an integer is a positive power of two.
		 * \tparam T Integer type other than bool.
		 * \param n Integer to test.
		 * \return True if n is positive and has exactly one bit set.
		 */
		template <typename T, _internal::cpp::enable_if_integer_except_bool_t<T> = true>
		constexpr bool is_power_of_two(T n) noexcept
		{
			using unsigned_type = _internal::cpp::make_unsigned_t<decltype(+n)>;
			return n > 0 && _internal::support::has_single_bit(static_cast<unsigned_type>(n));
		}

		/**
		 * \brief Short form of ccm::ext::is_power_of_two.
		 * \tparam T Integer type other than bool.
		 * \param n Integer to test.
		 * \return True if n is a positive power of two.
		 */
		template <typename T, _internal::cpp::enable_if_integer_except_bool_t<T> = true>
		constexpr bool ispow2(T n) noexcept
		{
			return is_power_of_two(n);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
