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
#include "ccmath/math/fmanip/__ilogb/builtin.hpp"
#include "ccmath/math/fmanip/__ilogb/kernel.hpp"
#include "ccmath/math/fmanip/__ilogb/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Extracts the unbiased integer exponent of a floating-point value.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return Unbiased base-2 exponent as int (or implementation-defined special values for zero/NaN).
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr int ilogb(T num) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::ilogb_rt(num);
		}

		if constexpr (_internal::builtin::has_constexpr_ilogb<T>)
		{
			if (_internal::builtin::is_finite_argument(num) && num != static_cast<T>(0))
			{
				return _internal::builtin::ilogb_ct(num);
			}
		}

		return _internal::gen::ilogb_gen(num);
	}

	/**
	 * \brief Extracts the unbiased integer exponent of a float.
	 * \param num Floating-point value.
	 * \return Unbiased base-2 exponent as int.
	 */
	constexpr int ilogbf(float num) noexcept
	{
		return ilogb(num);
	}

	/**
	 * \brief Extracts the unbiased integer exponent of a long double.
	 * \param num Floating-point value.
	 * \return Unbiased base-2 exponent as int.
	 */
	constexpr int ilogbl(long double num) noexcept
	{
		return ilogb(num);
	}

} // namespace ccm
