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
 * \file ccmath/ext/abs_diff.hpp
 * \ingroup ext
 * \brief Unsigned distance between integers.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Computes the absolute difference between two integers.
		 * \tparam T Integer type other than bool.
		 * \param lhs First integer.
		 * \param rhs Second integer.
		 * \return The distance between lhs and rhs in the corresponding unsigned type.
		 */
		template <typename T,
				  typename = _internal::cpp::enable_if_t<_internal::cpp::is_integral_v<T> && !_internal::cpp::is_same_v<_internal::cpp::remove_cv_t<T>, bool>>,
				  typename Unsigned = _internal::cpp::make_unsigned_t<T>>
		constexpr Unsigned abs_diff(T lhs, T rhs) noexcept
		{
			static_assert(_internal::cpp::is_same_v<Unsigned, _internal::cpp::make_unsigned_t<T>>);
			const auto x = static_cast<Unsigned>(lhs);
			const auto y = static_cast<Unsigned>(rhs);
			return static_cast<Unsigned>(lhs > rhs ? x - y : y - x);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
