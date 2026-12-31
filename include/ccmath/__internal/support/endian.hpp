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
#include "../cpp/cstdint.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace helpers
	{
		enum class endian : cpp::uint16_t
		{
		// TODO: Add support for other compilers besides just MSVC, GCC, and Clang.

#if defined(_MSC_VER) && !defined(__clang__)
			little = 0,
			big	   = 1,
			native = little
#else
			little = __ORDER_LITTLE_ENDIAN__,
			big	   = __ORDER_BIG_ENDIAN__,
			native = __BYTE_ORDER__
#endif
		};
	} // namespace helpers

CCM_END_INTERNAL_NAMESPACE

/// \endcond
