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

#include "../config/abi.hpp"
#include "../predef/has_builtin.hpp"

#if CCM_HAS_BUILTIN(__builtin_is_constant_evaluated)
	#define CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED
#endif

// GCC/Clang 9 and later has __builtin_is_constant_evaluated
#if (defined(__GNUC__) && (__GNUC__ >= 9)) || (defined(__clang__) && (__clang_major__ >= 9))
	#define CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED
#endif

// Visual Studio 2019 and later supports __builtin_is_constant_evaluated
#if defined(_MSC_FULL_VER) && (_MSC_FULL_VER >= 192528326)
	#define CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED
#endif

#ifndef CCM_IF_CONSTEVAL
	#if defined(__cpp_if_consteval) && __cpp_if_consteval >= 202106L
		#define CCM_IF_CONSTEVAL if consteval
	#else
		#define CCM_IF_CONSTEVAL if (__builtin_is_constant_evaluated())
	#endif
#endif

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		constexpr bool is_constant_evaluated() noexcept
		{
#ifdef CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED
			return __builtin_is_constant_evaluated();
#else
			return false;
#endif
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond
