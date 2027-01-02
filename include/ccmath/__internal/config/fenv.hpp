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

#if defined(CCM_CONFIG_DISABLE_FENV) // Report round-to-nearest and skip exception signaling.
#elif !defined(__has_include)

	// Assume <cfenv> when the compiler cannot probe for headers.
	#define CCM_CONFIG_FENV_USE_CFENV 1
#elif defined(CCM_CONFIG_FORCE_FENV_H)
	#if __has_include(<fenv.h>)
		#define CCM_CONFIG_FENV_USE_FENV_H 1
	#endif
#elif __has_include(<cfenv>)
	#define CCM_CONFIG_FENV_USE_CFENV 1
#elif __has_include(<fenv.h>)
	#define CCM_CONFIG_FENV_USE_FENV_H 1
#endif

#if defined(CCM_CONFIG_FENV_USE_CFENV)
	#include <cfenv>
#elif defined(CCM_CONFIG_FENV_USE_FENV_H)
	#include <fenv.h>
#endif

#if defined(CCM_CONFIG_FENV_USE_CFENV) || defined(CCM_CONFIG_FENV_USE_FENV_H)
	#if defined(FE_TONEAREST) && defined(FE_DOWNWARD) && defined(FE_UPWARD) && defined(FE_TOWARDZERO)
		#if defined(FE_INVALID) && defined(FE_DIVBYZERO) && defined(FE_OVERFLOW) && defined(FE_UNDERFLOW) && defined(FE_INEXACT)
			#define CCM_CONFIG_HAS_FENV 1
		#endif
	#endif
#endif

#ifdef CCM_CONFIG_HAS_FENV
	#define CCM_FE_TONEAREST  FE_TONEAREST
	#define CCM_FE_DOWNWARD	  FE_DOWNWARD
	#define CCM_FE_UPWARD	  FE_UPWARD
	#define CCM_FE_TOWARDZERO FE_TOWARDZERO
	#define CCM_FE_INVALID	  FE_INVALID
	#define CCM_FE_DIVBYZERO  FE_DIVBYZERO
	#define CCM_FE_OVERFLOW	  FE_OVERFLOW
	#define CCM_FE_UNDERFLOW  FE_UNDERFLOW
	#define CCM_FE_INEXACT	  FE_INEXACT
#else

	// Keep fallback rounding modes distinct for switch statements.
	#define CCM_FE_TONEAREST  0x0000
	#define CCM_FE_DOWNWARD	  0x0400
	#define CCM_FE_UPWARD	  0x0800
	#define CCM_FE_TOWARDZERO 0x0C00
	#define CCM_FE_INVALID	  0x01
	#define CCM_FE_DIVBYZERO  0x04
	#define CCM_FE_OVERFLOW	  0x08
	#define CCM_FE_UNDERFLOW  0x10
	#define CCM_FE_INEXACT	  0x20
#endif

#ifdef CCM_CONSTEXPR_ROUNDING_MODE
	#if defined(FE_TONEAREST) && defined(FE_UPWARD) && defined(FE_DOWNWARD) && defined(FE_TOWARDZERO)
		#define CCM_DETAIL_MODE CCM_CONSTEXPR_ROUNDING_MODE
	#else
		#define CCM_DETAIL_MODE_FE_TONEAREST  0, CCM_FE_TONEAREST
		#define CCM_DETAIL_MODE_FE_UPWARD	  0, CCM_FE_UPWARD
		#define CCM_DETAIL_MODE_FE_DOWNWARD	  0, CCM_FE_DOWNWARD
		#define CCM_DETAIL_MODE_FE_TOWARDZERO 0, CCM_FE_TOWARDZERO

		#define CCM_DETAIL_MODE_SELECT(first, value, ...) value
		#define CCM_DETAIL_MODE_EXPAND(args)			  CCM_DETAIL_MODE_SELECT args
		#define CCM_DETAIL_MODE_VALUE(mode)				  CCM_DETAIL_MODE_EXPAND((CCM_DETAIL_MODE_##mode, mode, 0))
		#define CCM_DETAIL_MODE_VALUE_OF(mode)			  CCM_DETAIL_MODE_VALUE(mode)
		#define CCM_DETAIL_MODE							  CCM_DETAIL_MODE_VALUE_OF(CCM_CONSTEXPR_ROUNDING_MODE)
	#endif

	#if defined(FE_UPWARD) && (CCM_DETAIL_MODE) == FE_UPWARD
		#define CCM_DETAIL_EXPECTED_MODE FE_UPWARD
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_UPWARD
	#elif defined(FE_DOWNWARD) && (CCM_DETAIL_MODE) == FE_DOWNWARD
		#define CCM_DETAIL_EXPECTED_MODE FE_DOWNWARD
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_DOWNWARD
	#elif defined(FE_TOWARDZERO) && (CCM_DETAIL_MODE) == FE_TOWARDZERO
		#define CCM_DETAIL_EXPECTED_MODE FE_TOWARDZERO
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_TOWARDZERO
	#elif defined(FE_TONEAREST) && (CCM_DETAIL_MODE) == FE_TONEAREST
		#define CCM_DETAIL_EXPECTED_MODE FE_TONEAREST
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_TONEAREST
	#elif (CCM_DETAIL_MODE) == CCM_FE_UPWARD
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_UPWARD
	#elif (CCM_DETAIL_MODE) == CCM_FE_DOWNWARD
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_DOWNWARD
	#elif (CCM_DETAIL_MODE) == CCM_FE_TOWARDZERO
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_TOWARDZERO
	#elif (CCM_DETAIL_MODE) == CCM_FE_TONEAREST
		#define CCM_DETAIL_ROUNDING_MODE CCM_FE_TONEAREST
	#else
		#error "Unsupported CCM_CONSTEXPR_ROUNDING_MODE"
	#endif

	#ifndef CCM_DETAIL_EXPECTED_MODE
		#define CCM_DETAIL_EXPECTED_MODE CCM_DETAIL_ROUNDING_MODE
	#endif

static_assert((CCM_DETAIL_MODE) == CCM_DETAIL_EXPECTED_MODE, "CCM_CONSTEXPR_ROUNDING_MODE must be a preprocessor constant");
#else
	#define CCM_DETAIL_ROUNDING_MODE CCM_FE_TONEAREST
#endif
