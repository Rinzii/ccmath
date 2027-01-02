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
 * \file ccmath/ext/ping_pong.hpp
 * \ingroup ext
 * \brief Triangular waves with a specified amplitude.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/fp/range_result.hpp"
#include "../math/basic/fabs.hpp"
#include "fract.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Reflects a value back and forth between zero and a peak.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param a Position along the wave.
		 * \param b Peak height.
		 * \return The height at a or zero if b is zero.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr T ping_pong(T a, T b) noexcept
		{
			if (b == 0)
			{
				return T(0);
			}

			return _internal::support::fp::deterministic_result(static_cast<T>(ccm::abs((ext::fract((a - b) / (b * 2.0)) * b * 2.0) - b)), a, b);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
