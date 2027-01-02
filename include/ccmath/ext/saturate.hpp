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
 * \file ccmath/ext/saturate.hpp
 * \ingroup ext
 * \brief Clamping to the unit interval.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "clamp.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Limits a floating-point value to the unit interval.
		 * \tparam T Floating-point type of the value and result.
		 * \param value Value to clamp.
		 * \return The value clamped to [0, 1].
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T saturate(T value) noexcept
		{
			return ext::clamp(value, T(0), T(1));
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
