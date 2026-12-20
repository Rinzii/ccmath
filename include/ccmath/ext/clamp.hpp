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
 * \file ccmath/ext/clamp.hpp
 * \ingroup ext
 * \brief Clamping to a closed interval.
 */

#pragma once

#include "../__internal/support/cmath_result.hpp"
#include "../math/basic/max.hpp"
#include "../math/basic/min.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	/**
	 * \brief Restricts a value to a closed interval.
	 * \tparam T Common type of the value and bounds.
	 * \param v Value to clamp.
	 * \param lo Lower bound.
	 * \param hi Upper bound.
	 * \return The nearer bound if v lies outside the interval or v otherwise.
	 */
	template <typename T>
	constexpr T clamp(T v, T lo = T{0}, T hi = T{1})
	{
		return ccm::min(ccm::max(v, lo), hi);
	}

	/**
	 * \brief Clamps a value after converting all arguments to their common type.
	 * \tparam TVal Type of the value.
	 * \tparam TLow Type of the lower bound.
	 * \tparam THigh Type of the upper bound.
	 * \param v Value to clamp.
	 * \param lo Lower bound.
	 * \param hi Upper bound.
	 * \return The clamped value in the common type.
	 */
	template <typename TVal, typename TLow, typename THigh>
	constexpr std::common_type_t<TVal, TLow, THigh> clamp(TVal v, TLow lo = TLow{0}, THigh hi = THigh{1})
	{
		using shared_type = std::common_type_t<TVal, TLow, THigh>;
		using _internal::support::cmath_promote;
		return ext::clamp(cmath_promote<shared_type>(v), cmath_promote<shared_type>(lo), cmath_promote<shared_type>(hi));
	}

	/**
	 * \}
	 */

} // namespace ccm::ext
