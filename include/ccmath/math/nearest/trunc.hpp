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
#include "ccmath/math/nearest/__trunc/builtin.hpp"
#include "ccmath/math/nearest/__trunc/kernel.hpp"
#include "ccmath/math/nearest/__trunc/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Returns the integral value nearest to x with the magnitude of the integral value always less than or equal to x.
	 * \tparam T The type of the input.
	 * \param num The value to truncate.
	 * \return Returns a truncated value.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr T trunc(T num) noexcept
	{
		if constexpr (_internal::builtin::has_constexpr_trunc<T>)
		{
			if (_internal::support::is_constant_evaluated())
			{
				return _internal::builtin::trunc_ct(num);
			}
		}

		if (_internal::support::is_constant_evaluated())
		{
			return _internal::gen::trunc_gen(num);
		}
		else
		{
			return _internal::rt::trunc_rt(num);
		}
	}

	/**
	 * \brief Returns the integral value nearest to x with the magnitude of the integral value always less than or equal to x.
	 * \tparam Integer The type of the input.
	 * \param num The value to truncate.
	 * \return Returns a truncated value.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double trunc(Integer num) noexcept
	{
		return static_cast<double>(num);
	}

	/**
	 * \brief Specialization for float that returns the integral value nearest to x with the magnitude of the integral value always less than or equal to x.
	 * \param num The float to truncate.
	 * \return Returns a truncated float.
	 */
	constexpr float truncf(float num) noexcept
	{
		return ccm::trunc<float>(num);
	}

	/**
	 * \brief Specialization for long double that returns the integral value nearest to x with the magnitude of the integral value always less than or equal to
	 * x.
	 * \param num The long double to truncate.
	 * \return Returns a truncated long double.
	 */
	constexpr long double truncl(long double num) noexcept
	{
		return ccm::trunc<long double>(num);
	}

} // namespace ccm
