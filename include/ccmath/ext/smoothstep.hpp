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
 * \file ccmath/ext/smoothstep.hpp
 * \ingroup ext
 * \brief Cubic Hermite interpolation between two edges.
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
		 * \brief Smoothly transitions from zero to one between two edges.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param edge0 Edge where the transition starts.
		 * \param edge1 Edge where the transition ends.
		 * \param x Position to evaluate.
		 * \return The cubic interpolation of the clamped position between the edges.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T smoothstep(T edge0, T edge1, T x)
		{
			// Scale, bias and saturate x to 0..1 range
			x = ext::clamp((x - edge0) / (edge1 - edge0));

			// Evaluate polynomial
			return x * x * (static_cast<T>(3) - static_cast<T>(2) * x);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
