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

#include "ccmath/math/fmanip/__scalbn/scalbn_double_impl.hpp"
#include "ccmath/math/fmanip/__scalbn/scalbn_float_impl.hpp"
#include "ccmath/math/fmanip/__scalbn/scalbn_ldouble_impl.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, typename Exp, std::enable_if_t<!std::is_integral_v<T> && std::is_integral_v<Exp>, bool> = true>
	constexpr T scalbn_gen(T num, Exp exp) noexcept
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return scalbn_float(num, exp);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return scalbn_double(num, exp);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return scalbn_ldouble(num, exp);
		}
		else
		{
			return static_cast<T>(scalbn_ldouble(num, exp));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond
