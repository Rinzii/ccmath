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

#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__fmod/builtin.hpp"
#include "ccmath/math/basic/__fmod/fmod_impl.hpp"
#include "ccmath/math/basic/__fmod/kernel.hpp"
#include "ccmath/math/basic/__fmod/system.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T fmod_rt(T x, T y) noexcept
	{
#if defined(CCM_CONFIG_SYSTEM_MATH)
		return detail::sys::fmod_call(x, y);
#else
		if constexpr (builtin::has_runtime_fmod<T>)
		{
			return builtin::fmod_rt(x, y);
		}
		else
		{
			// No builtin and no system math, so use the exact FPBits reduction. It is exact for every magnitude.
			if constexpr (std::is_same_v<T, long double>)
			{
				return static_cast<T>(_internal::fmod(static_cast<double>(x), static_cast<double>(y)));
			}
			else
			{
				return _internal::fmod(x, y);
			}
		}
#endif
	}

} // namespace ccm::_internal::rt

namespace ccm::_internal::impl
{

	template <typename T>
	constexpr T fmod_impl_check(T x, T y) noexcept
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			if (!support::is_constant_evaluated())
			{
				return rt::fmod_rt(x, y);
			}
		}

		return gen::fmod_gen(x, y);
	}

	template <typename T, typename U, typename TC = std::common_type_t<T, U>>
	constexpr TC fmod_impl_type_check(T x, U y) noexcept
	{
		return fmod_impl_check(static_cast<TC>(x), static_cast<TC>(y));
	}

} // namespace ccm::_internal::impl

/// \endcond
