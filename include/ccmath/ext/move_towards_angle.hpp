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
 * \file ccmath/ext/move_towards_angle.hpp
 * \ingroup ext
 * \brief Motion along the shortest arc with a bounded step.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/fp/range_result.hpp"
#include "delta_angle.hpp"
#include "move_towards.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Moves an angle toward a target along the shortest arc.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param current Starting angle in radians.
		 * \param target Target angle in radians.
		 * \param max_delta Maximum nonnegative rotation in radians.
		 * \return The angle in radians after at most one step.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T move_towards_angle(T current, T target, T max_delta) noexcept
		{
			const T delta = ext::delta_angle(current, target);
			return _internal::support::fp::deterministic_result(ext::move_towards(current, current + delta, max_delta), current, target, max_delta);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
