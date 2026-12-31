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
 * \file ccmath/ext/cubic.hpp
 * \ingroup ext
 * \brief Cubic interpolation between adjacent samples.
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
		 * \brief Interpolates between the middle two of four samples.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T cubic(T y0, T y1, T y2, T y3, T t)
		{
			const T a0 = y3 - y2 - y0 + y1;
			const T a1 = y0 - y1 - a0;
			const T a2 = y2 - y0;
			const T a3 = y1;

			const T t2 = t * t;

			return _internal::support::fp::deterministic_result((a0 * t * t2) + (a1 * t2) + (a2 * t) + a3, y0, y1, y2, y3, t);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
