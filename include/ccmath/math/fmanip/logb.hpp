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
#include "ccmath/math/fmanip/__logb/builtin.hpp"
#include "ccmath/math/fmanip/__logb/kernel.hpp"
#include "ccmath/math/fmanip/__logb/policy.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Extracts the unbiased exponent of a floating-point value as a floating-point result.
	 * \tparam T Floating-point type.
	 * \param num Floating-point value.
	 * \return Unbiased exponent of num in the return type T.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T logb(T num) noexcept
	{
		if (!_internal::support::is_constant_evaluated())
		{
			return _internal::rt::logb_rt(num);
		}

		const T reference = _internal::gen::logb_gen(num);
		if constexpr (_internal::builtin::has_constexpr_logb<T>)
		{
			if (_internal::builtin::can_fold(reference, num))
			{
				return _internal::builtin::logb_ct(num);
			}
		}

		return reference;
	}

	/**
	 * \brief Extracts the unbiased exponent of a float.
	 * \param num Floating-point value.
	 * \return Unbiased exponent as float.
	 */
	constexpr float logbf(float num) noexcept
	{
		return logb(num);
	}

	/**
	 * \brief Extracts the unbiased exponent of a long double.
	 * \param num Floating-point value.
	 * \return Unbiased exponent as long double.
	 */
	constexpr long double logbl(long double num) noexcept
	{
		return logb(num);
	}

} // namespace ccm
