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

#include <cfloat>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		// Check for the availability of C23's _Float128 type.
		// Currently, _Float128 is available in GCC 7 or later when compiling in C mode.
		// Clang does not define _Float128 and instead uses __float128, and only on x86-64 targets.
#if defined(__STDC_IEC_60559_BFP__) && !defined(__clang__) && !defined(__cplusplus)
	#define CCM_TYPES_HAS_FLOAT128
		typedef _Float128 float128;

		// If _Float128 is not available, check for __float128.
		// Occasionally, __SIZEOF_FLOAT128__ is defined by gcc and clang to notify the
		// availability of __float128. Clang also defines the macro __FLOAT128__ to
		// identify the availability of __float128 type. As specified here: https://reviews.llvm.org/D15120
#elif defined(__FLOAT128__) || defined(__SIZEOF_FLOAT128__)
	#define CCM_TYPES_HAS_FLOAT128
		using float128 = __float128;

		// If neither _Float128 nor __float128 are available, check if long double is 128 bits.
#elif (LDBL_MANT_DIG == 113)
	#define CCM_TYPES_HAS_FLOAT128
	#define CCM_TYPES_FLOAT128_IS_LONG_DOUBLE
		using float128 = long double;
#endif
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond
