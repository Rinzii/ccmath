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
 * \file ccmath/ext/unlerp.hpp
 * \ingroup ext
 * \brief Unclamped inverse linear interpolation.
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

		namespace unsafe
		{
			/**
			 * \ingroup ext_unsafe
			 * \brief Computes the interpolation parameter without checking for a zero interval length.
			 */
			template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
			constexpr T unlerp(T start, T end, T value) noexcept
			{
				return _internal::support::fp::deterministic_result((value - start) / (end - start), start, end, value);
			}
		} // namespace unsafe

		/**
		 * \brief Finds the position of a value relative to two endpoints.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T unlerp(T start, T end, T value) noexcept
		{
			const T length = end - start;

			if (length == T(0))
			{
				return T(0);
			}

			return ext::unsafe::unlerp(start, end, value);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
