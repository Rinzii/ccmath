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

#include "ccmath/__internal/config/compiler.hpp"
#include "ccmath/__internal/math/policy/type_split.hpp"
#include "ccmath/__internal/support/fp/directional_rounding_utils.hpp"
#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/nearest/__round/builtin.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	[[nodiscard]] inline T round_rt(T num) noexcept
	{
#ifndef CCMATH_COMPILER_GCC
		if constexpr (builtin::has_runtime_round<T>)
		{
			return builtin::round_rt(num);
		}
		else
#endif
		{
			if (gen::isinf_gen(num) || num == static_cast<T>(0) || gen::isnan_gen(num))
			{
				return num;
			}

			constexpr int round_mode = static_cast<int>(support::fp::rounding_mode::eToNearestFromZero);
			return support::fp::directional_round(num, round_mode);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond
