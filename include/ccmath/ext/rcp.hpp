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
 * \file ccmath/ext/rcp.hpp
 * \ingroup ext
 * \brief Floating-point reciprocals.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/fp/range_result.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Computes the reciprocal by floating-point division.
		 * \tparam T Floating-point type of the divisor and result.
		 * \param x Divisor.
		 * \return One divided by x.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T rcp(T x) noexcept
		{
			if (_internal::support::fp::needs_explicit_nan(x))
			{
				return _internal::support::fp::nan_from_inputs(x);
			}

			return static_cast<T>(1) / x;
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
