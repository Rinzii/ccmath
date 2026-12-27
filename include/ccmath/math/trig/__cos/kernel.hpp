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

#include "../../../__internal/math/trig/sincos_double_impl.hpp"
#include "../../../__internal/math/trig/sincos_float_impl.hpp"
#include "../../../__internal/math/trig/sincos_long_double_impl.hpp"
#include "../../../__internal/support/fp/range_result.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T cos_gen(T num) noexcept
	{
		if (support::fp::is_deterministic_nan(num))
		{
			return support::fp::nan_from_inputs(num);
		}

		if constexpr (std::is_same_v<T, float>)
		{
			return _internal::cos_float(num);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::cos_double(num);
		}
		else if constexpr (std::is_same_v<T, long double> && _internal::impl::extended::digits > std::numeric_limits<double>::digits)
		{
			return _internal::impl::extended::trig_impl(num, _internal::impl::extended::TrigKind::cosine);
		}
		else
		{
			return static_cast<T>(_internal::cos_double(static_cast<double>(num)));
		}
	}

} // namespace ccm::_internal::gen

/// \endcond
