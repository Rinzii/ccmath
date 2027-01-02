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
 * \file ccmath/ext/normalize.hpp
 * \ingroup ext
 * \brief Normalization to the unit interval.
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

		namespace unsafe
		{
			/**
			 * \ingroup ext_unsafe
			 * \brief Normalizes a value without checking for a zero interval length.
			 * \tparam T Floating-point type of the arguments and result.
			 * \param value Value to normalize.
			 * \param min Endpoint mapped to zero.
			 * \param max Endpoint mapped to one.
			 * \return The relative position clamped to [0, 1].
			 */
			template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
			constexpr T normalize(T value, T min = T(0), T max = T(1)) noexcept
			{
				return ext::clamp((value - min) / (max - min), T(0), T(1));
			}
		} // namespace unsafe

		/**
		 * \brief Maps a value into the unit interval.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param value Value to normalize.
		 * \param min Endpoint mapped to zero.
		 * \param max Endpoint mapped to one.
		 * \return The relative position clamped to [0, 1] or zero for an interval of zero length.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T normalize(T value, T min = T(0), T max = T(1)) noexcept
		{
			const T length = max - min;

			if (length == T(0))
			{
				return T(0);
			}

			return ext::unsafe::normalize(value, min, max);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
