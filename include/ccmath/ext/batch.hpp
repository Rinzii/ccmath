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
 * \file ccmath/ext/batch.hpp
 * \ingroup ext
 * \brief Elementwise operations on contiguous arrays.
 */
#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/cstdint.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../math/basic/__fmod/packed.hpp"
#include "../math/power/__sqrt/packed.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext::batch
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Compute the principal square root of each element.
		 * \param x Array of inputs.
		 * \param out Output array. May be exactly x. Partial overlap is unsupported.
		 * \param count Number of elements in each array.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr void sqrt(const T * x, T * out, _internal::cpp::size_t count) noexcept
		{
			_internal::simd::square_roots(x, out, count);
		}

		/**
		 * \brief Compute the truncating remainder of each pair of inputs.
		 * \param x Array of dividends.
		 * \param y Array of divisors.
		 * \param out Output array. May be exactly x or y. Partial overlap is unsupported.
		 * \param count Number of elements in each array.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr void fmod(const T * x, const T * y, T * out, _internal::cpp::size_t count) noexcept
		{
			_internal::simd::remainders<false, false>(x, y, out, nullptr, count);
		}

		/**
		 * \brief Compute the remainder of each pair using the nearest even quotient on ties.
		 * \param x Array of dividends.
		 * \param y Array of divisors.
		 * \param out Output array. May be exactly x or y. Partial overlap is unsupported.
		 * \param count Number of elements in each array.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr void remainder(const T * x, const T * y, T * out, _internal::cpp::size_t count) noexcept
		{
			_internal::simd::remainders<true, false>(x, y, out, nullptr, count);
		}

		/**
		 * \brief Compute nearest-even remainders and signed low quotient bits.
		 * \param x Array of dividends.
		 * \param y Array of divisors.
		 * \param out Output array. May be exactly x or y. Partial overlap is unsupported.
		 * \param quo Separate array for the signed low three bits of each quotient.
		 * \param count Number of elements in each array.
		 */
		template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
		constexpr void remquo(const T * x, const T * y, T * out, int * quo, _internal::cpp::size_t count) noexcept
		{
			_internal::simd::remainders<true, true>(x, y, out, quo, count);
		}

		/**
		 * \}
		 */
	} // namespace ext::batch

CCM_END_NAMESPACE
