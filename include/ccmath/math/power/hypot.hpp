/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/power/__hypot/builtin.hpp"
#include "ccmath/math/power/__hypot/kernel.hpp"
#include "ccmath/math/power/__hypot/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Computes the length of the hypotenuse from two coordinates.
	 * \tparam T Floating-point type.
	 * \param x First value.
	 * \param y Second value.
	 * \return sqrt(x*x + y*y) computed with scaling behavior suitable for floating-point range.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T hypot(T x, T y) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::hypot_rt<T>(x, y);
		}

		T result{};
		if (_internal::impl::hypot_range(x, y, T(0), result))
		{
			return result;
		}

		const T reference = _internal::impl::hypot_impl(x, y);
		if constexpr (_internal::builtin::has_constexpr_hypot<T>)
		{
			if (_internal::builtin::can_fold(reference, x, y))
			{
				return _internal::builtin::hypot_ct(x, y);
			}
		}

		return reference;
	}

	namespace _internal::impl
	{
		template <typename T>
		constexpr T hypot3(T x, T y, T z) noexcept
		{
			if (_internal::support::is_constant_evaluated())
			{
				T result{};
				if (_internal::impl::hypot_range(x, y, z, result))
				{
					return result;
				}

				if (_internal::support::fp::FPBits<T>(x).is_subnormal() && _internal::support::fp::FPBits<T>(y).is_subnormal())
				{
					return ccm::hypot(ccm::hypot(z, x), y);
				}
			}

			return ccm::hypot(ccm::hypot(x, y), z);
		}
	} // namespace _internal::impl

	/**
	 * \brief Computes the length of the three-dimensional hypotenuse.
	 * \tparam T Floating-point type.
	 * \param x First value.
	 * \param y Second value.
	 * \param z Third value.
	 * \return sqrt(x*x + y*y + z*z) computed with the same scaling behavior as the 2-argument overload.
	 */
	constexpr float hypot(float x, float y, float z) noexcept
	{
		return _internal::impl::hypot3(x, y, z);
	}

	constexpr double hypot(double x, double y, double z) noexcept
	{
		return _internal::impl::hypot3(x, y, z);
	}

	constexpr long double hypot(long double x, long double y, long double z) noexcept
	{
		return _internal::impl::hypot3(x, y, z);
	}

	template <typename Arithmetic1, typename Arithmetic2, typename Arithmetic3,
			  std::enable_if_t<std::is_arithmetic_v<Arithmetic1> && std::is_arithmetic_v<Arithmetic2> && std::is_arithmetic_v<Arithmetic3>, bool> = true>
	constexpr auto hypot(Arithmetic1 x, Arithmetic2 y, Arithmetic3 z) noexcept
	{
		using shared_type = std::common_type_t<Arithmetic1, Arithmetic2, Arithmetic3>;
		return ccm::hypot(static_cast<shared_type>(x), static_cast<shared_type>(y), static_cast<shared_type>(z));
	}

	/**
	 * \brief Computes the hypotenuse for float values.
	 * \param x First value.
	 * \param y Second value.
	 * \return Hypotenuse length as float.
	 */
	constexpr float hypotf(float x, float y) noexcept
	{
		return ccm::hypot(x, y);
	}

	/**
	 * \brief Computes the hypotenuse for long double values.
	 * \param x First value.
	 * \param y Second value.
	 * \return Hypotenuse length as long double.
	 */
	constexpr long double hypotl(long double x, long double y) noexcept
	{
		return ccm::hypot(x, y);
	}

} // namespace ccm

/// \ingroup power
