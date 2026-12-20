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

// Implementation of cmath floating point macros based on supported compilers

// Currently supported compilers:
// - GCC
// - Clang
// - Apple Clang
// - MSVC
// - Intel DPC++
// - Nvidia HPC SDK
// - AMD AOCC
// - EDG
// - Emscripten

#include "../../../__internal/config/platform/check_platform_support.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	struct floating_point_defines
	{
#if defined(CCM_CONFIG_DETERMINISTIC)
		static constexpr int eFP_NAN	   = 0;
		static constexpr int eFP_INFINITE  = 1;
		static constexpr int eFP_ZERO	   = 2;
		static constexpr int eFP_SUBNORMAL = 3;
		static constexpr int eFP_NORMAL	   = 4;
#elif defined(CCM_TARGET_PLATFORM_WINDOWS) && !defined(__MINGW32__) // Mirrors the corecrt definitions
		static constexpr int eFP_NAN	   = 2;
		static constexpr int eFP_INFINITE  = 1;
		static constexpr int eFP_ZERO	   = 0;
		static constexpr int eFP_SUBNORMAL = -2;
		static constexpr int eFP_NORMAL	   = -1;
#elif defined(__MINGW32__)
		static constexpr int eFP_NAN	   = 0x0100;
		static constexpr int eFP_NORMAL	   = 0x0400;
		static constexpr int eFP_INFINITE  = eFP_NAN | eFP_NORMAL;
		static constexpr int eFP_ZERO	   = 0x4000;
		static constexpr int eFP_SUBNORMAL = eFP_NORMAL | eFP_ZERO;
#elif defined(CCM_TARGET_PLATFORM_APPLE) // Darwin has a different set of defines than generic Clang.
		static constexpr int eFP_NAN	   = 1;
		static constexpr int eFP_INFINITE  = 2;
		static constexpr int eFP_ZERO	   = 3;
		static constexpr int eFP_SUBNORMAL = 5;
		static constexpr int eFP_NORMAL	   = 4;
#elif defined(CCM_TARGET_PLATFORM_FREEBSD) || defined(CCM_TARGET_PLATFORM_OPENBSD) || defined(CCM_TARGET_PLATFORM_ANDROID)
		static constexpr int eFP_NAN	   = 0x02;
		static constexpr int eFP_INFINITE  = 0x01;
		static constexpr int eFP_ZERO	   = 0x10;
		static constexpr int eFP_SUBNORMAL = 0x08;
		static constexpr int eFP_NORMAL	   = 0x04;
#elif defined(CCM_TARGET_PLATFORM_NETBSD)
		static constexpr int eFP_NAN	   = 1;
		static constexpr int eFP_INFINITE  = 0;
		static constexpr int eFP_ZERO	   = 4;
		static constexpr int eFP_SUBNORMAL = 3;
		static constexpr int eFP_NORMAL	   = 2;
#else
		static constexpr int eFP_NAN	   = 0;
		static constexpr int eFP_INFINITE  = 1;
		static constexpr int eFP_ZERO	   = 2;
		static constexpr int eFP_SUBNORMAL = 3;
		static constexpr int eFP_NORMAL	   = 4;
#endif
	};

} // namespace ccm::_internal::impl

/// \endcond
