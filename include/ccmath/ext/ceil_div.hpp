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
 * \file ccmath/ext/ceil_div.hpp
 * \ingroup ext
 * \brief Integer division rounded toward positive infinity.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/limits.hpp"
#include "../__internal/cpp/type_traits.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Rounds an integer quotient toward positive infinity.
		 * \tparam T Integer type other than bool.
		 * \param value Dividend.
		 * \param divisor Divisor.
		 * \return The ceiling of the quotient or zero if divisor is zero.
		 */
		template <typename T, _internal::cpp::enable_if_integer_except_bool_t<T> = true>
		constexpr T ceil_div(T value, T divisor) noexcept
		{
			if (divisor == T(0))
			{
				return T(0);
			}

			// Divide first, then add the correction, so there is no pre-division addition that can overflow.
			if constexpr (_internal::cpp::is_signed_v<T>)
			{
				if (value == _internal::cpp::numeric_limits<T>::min() && divisor == -1)
				{
					return _internal::cpp::numeric_limits<T>::max();
				}

				const bool quotient_positive = (value < 0) == (divisor < 0);
				return static_cast<T>(value / divisor + (value % divisor != 0 && quotient_positive));
			}
			else
			{
				return static_cast<T>(value / divisor + (value % divisor != 0));
			}
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
