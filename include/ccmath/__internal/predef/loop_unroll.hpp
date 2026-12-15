#pragma once

#include "../config/compiler/clang_based.hpp"
#include "../config/compiler/gcc.hpp"

#ifdef CCMATH_COMPILER_CLANG_BASED
	#define CCM_LOOP_UNROLL _Pragma("unroll")

	#define CCM_LOOP_NOUNROLL _Pragma("nounroll")
#elif defined(CCMATH_COMPILER_GCC) && CCMATH_COMPILER_GCC_VER_MAJOR >= 8
	#define CCM_LOOP_UNROLL _Pragma("GCC unroll 2048")

	#define CCM_LOOP_NOUNROLL _Pragma("GCC unroll 0")
#else
	#define CCM_LOOP_UNROLL

	#define CCM_LOOP_NOUNROLL
#endif
