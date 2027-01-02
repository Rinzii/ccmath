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

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/cmath_result.hpp"
#include "../math/basic/max.hpp"
#include "../math/basic/min.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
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
		template <typename TVal, typename TLow, typename THigh,
				  typename = _internal::support::enable_if_mixed_t<_internal::cpp::common_type_t<TVal, TLow, THigh>, TVal, TLow, THigh>>
		constexpr auto clamp(TVal v, TLow lo = TLow{0}, THigh hi = THigh{1})
		{
			using shared_type = _internal::cpp::common_type_t<TVal, TLow, THigh>;
			using _internal::support::cmath_promote;
			return ext::clamp(cmath_promote<shared_type>(v), cmath_promote<shared_type>(lo), cmath_promote<shared_type>(hi));
		}

		/**
		 * \}
		 */

#ifndef CCM_DOXYGEN
		template <typename T, typename U, typename V, _internal::support::enable_if_same_t<T, U, V> = true>
		constexpr T clamp(T v, T lo = T{0}, V hi = V{1})
		{
			return ext::clamp<T>(v, lo, hi);
		}
#endif
	} // namespace ext

CCM_END_NAMESPACE
