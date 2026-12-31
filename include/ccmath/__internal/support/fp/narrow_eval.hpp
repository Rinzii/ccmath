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

#include "../../config/abi.hpp"
#include "../../config/arch/targets/x86.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../types/fp_types.hpp"
#include "../is_constant_evaluated.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		// Clang can emit x87 arithmetic even with FLT_EVAL_METHOD equal to zero.
		template <typename T>
		inline constexpr bool has_excess_precision =
#if CCM_FLT_EVAL_METHOD == 2 || (defined(CCM_TARGET_ARCH_X86_32) && !defined(__SSE2_MATH__) && (!defined(_M_IX86_FP) || _M_IX86_FP < 2))
			cpp::is_floating_point_v<T> && cpp::numeric_limits<T>::digits <= cpp::numeric_limits<double>::digits;
#elif CCM_FLT_EVAL_METHOD == 1
			cpp::is_same_v<T, float>;
#else
			false;
#endif

		template <typename T>
		[[nodiscard]] constexpr T narrow_eval(T value) noexcept
		{
			if constexpr (has_excess_precision<T>)
			{
				if (!is_constant_evaluated())
				{
					volatile T narrowed = value;
					return narrowed;
				}
			}

			return value;
		}
	} // namespace support::fp

CCM_END_INTERNAL_NAMESPACE

/// \endcond
