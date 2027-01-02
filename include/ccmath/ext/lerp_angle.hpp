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
 * \file ccmath/ext/lerp_angle.hpp
 * \ingroup ext
 * \brief Linear interpolation along the shortest arc.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/fp/range_result.hpp"
#include "delta_angle.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Interpolates between angles along the shortest arc.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param start Starting angle in radians.
		 * \param end Target angle in radians.
		 * \param t Unclamped interpolation parameter.
		 * \return The angle in radians relative to the same origin as start.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T lerp_angle(T start, T end, T t) noexcept
		{
			return _internal::support::fp::deterministic_result(start + (ext::delta_angle(start, end) * t), start, end, t);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
