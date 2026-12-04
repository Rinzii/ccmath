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

#include "ccmath/__internal/config/compiler.hpp" // Identify the compiler
#include "ccmath/__internal/support/always_false.hpp"

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::helpers
{

	struct floating_point_defines
	{
#if defined(CCMATH_COMPILER_MSVC) || defined(CCMATH_COMPILER_CLANG_CL) // Mirrors the corecrt definitions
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
#elif defined(__APPLE__) && defined(__MACH__) // Darwin has a different set of defines than generic Clang.
		static constexpr int eFP_NAN	   = 1;
		static constexpr int eFP_INFINITE  = 2;
		static constexpr int eFP_ZERO	   = 3;
		static constexpr int eFP_SUBNORMAL = 5;
		static constexpr int eFP_NORMAL	   = 4;
#elif defined(CCMATH_COMPILER_NVIDIA_HPC)	  // Nvidia HPC SDK has a different set of defines than GCC
		static constexpr int eFP_NAN	   = 0;
		static constexpr int eFP_INFINITE  = 1;
		static constexpr int eFP_ZERO	   = 2;
		static constexpr int eFP_SUBNORMAL = 2;
		static constexpr int eFP_NORMAL	   = 4;
#elif defined(CCMATH_COMPILER_INTEL)		  // Intel OneAPI DPC++ has a different set of defines than Clang
		static constexpr int eFP_NAN	   = 2;
		static constexpr int eFP_INFINITE  = 1;
		static constexpr int eFP_ZERO	   = 0;
		static constexpr int eFP_SUBNORMAL = -2;
		static constexpr int eFP_NORMAL	   = -1;
#elif defined(CCMATH_COMPILER_CLANG) || defined(CCMATH_COMPILER_GCC) || defined(CCMATH_COMPILER_CLANG_BASED) // Clang and GCC have the same defines
		static constexpr int eFP_NAN	   = 0;
		static constexpr int eFP_INFINITE  = 1;
		static constexpr int eFP_ZERO	   = 2;
		static constexpr int eFP_SUBNORMAL = 3;
		static constexpr int eFP_NORMAL	   = 4;
#else
	#error "FP_* macros are extremely implementation specific and are not defined for this compiler. Please add support for this compiler."
#endif
	};

} // namespace ccm::_internal::support::helpers

/// \endcond
