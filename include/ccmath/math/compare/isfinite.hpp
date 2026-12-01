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

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/compare/__isfinite/builtin.hpp"

#include <type_traits>

namespace ccm
{

	/**
	 * \brief Checks if the given number has a finite value.
	 * \tparam T The type of the number.
	 * \param num A floating-point or integer value
	 * \return true if the number has a finite value, false otherwise.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr bool isfinite(T num)
	{
		if constexpr (_internal::builtin::has_constexpr_isfinite<T>)
		{
			return _internal::builtin::isfinite_ct(num);
		}
		else
		{
			using FPBits_t = _internal::support::fp::FPBits<T>;
			const FPBits_t num_bits(num);
			return num_bits.is_finite();
		}
	}

	/**
	 * \brief Checks if the given number has a finite value.
	 * \tparam Integer The type of the integer.
	 * \return true if the number has a finite value, false otherwise.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr bool isfinite(Integer /* x */)
	{
		return true; // All integers are finite
	}

} // namespace ccm
