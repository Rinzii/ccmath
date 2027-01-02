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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/expo/extended.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../numbers.hpp"
#include "../__log/kernel.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		constexpr T log10_gen(T num) noexcept
		{
			if constexpr (cpp::numeric_limits<T>::digits > cpp::numeric_limits<double>::digits)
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
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
