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
 * \file ccmath/ext/remap.hpp
 * \ingroup ext
 * \brief Linear mapping between intervals.
 */

#pragma once

#include "../__internal/support/fp/range_result.hpp"

#include <type_traits>

namespace ccm::ext
{
	/**
	 * \addtogroup ext
	 * \{
	 */

	namespace unsafe
	{
		/**
		 * \ingroup ext_unsafe
		 * \brief Maps a value without checking for a zero source length.
		 * \tparam T Floating-point type of the arguments and result.
		 * \param src_start First source endpoint.
		 * \param src_end Second source endpoint.
		 * \param dst_start First destination endpoint.
		 * \param dst_end Second destination endpoint.
		 * \param x Source value to map.
		 * \return The corresponding destination value without clamping.
		 */
		template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
		constexpr T remap(T src_start, T src_end, T dst_start, T dst_end, T x) noexcept
		{
			const T mapped = dst_start + ((x - src_start) * (dst_end - dst_start)) / (src_end - src_start);
			return _internal::support::fp::deterministic_result(mapped, src_start, src_end, dst_start, dst_end, x);
		}
	} // namespace unsafe

	/**
	 * \brief Maps a value linearly from one interval to another.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param src_start First source endpoint.
	 * \param src_end Second source endpoint.
	 * \param dst_start First destination endpoint.
	 * \param dst_end Second destination endpoint.
	 * \param x Source value to map.
	 * \return The unclamped destination value or dst_start for a zero source length.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T remap(T src_start, T src_end, T dst_start, T dst_end, T x) noexcept
	{
		const T length = src_end - src_start;

		if (length == T(0))
		{
			return dst_start;
		}

		return ext::unsafe::remap(src_start, src_end, dst_start, dst_end, x);
	}

	/**
	 * \}
	 */

} // namespace ccm::ext
