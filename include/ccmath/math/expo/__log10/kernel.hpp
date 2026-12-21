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

#include "../../../__internal/math/expo/extended.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../numbers.hpp"
#include "../__log/kernel.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T log10_gen(T num) noexcept
	{
		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return _internal::impl::extended::logarithm<_internal::impl::extended::Logarithm::decimal>(num);
		}
		else
		{
			const T value = log_gen(num);
			// Multiplying a NaN can lose its sign or payload and prevent constant evaluation.
			return support::fp::FPBits<T>(value).is_finite() ? value * numbers::log10e_v<T> : value;
		}
	}

} // namespace ccm::_internal::gen

/// \endcond
