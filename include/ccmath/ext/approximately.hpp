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
 * \file ccmath/ext/approximately.hpp
 * \ingroup ext
 * \brief Floating-point comparison with an absolute tolerance.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../math/basic/fabs.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Compares two values within an absolute tolerance.
		 * \tparam T Floating-point type of the values and tolerance.
		 * \param lhs First value.
		 * \param rhs Second value.
		 * \param epsilon Maximum absolute difference.
		 * \return True if the absolute difference is at most epsilon.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr bool approximately(T lhs, T rhs, T epsilon) noexcept
		{
			return ccm::abs(lhs - rhs) <= epsilon;
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
