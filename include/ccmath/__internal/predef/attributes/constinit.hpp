#pragma once

#include "../../config/compiler/gcc.hpp"
#include "../has_attribute.hpp"

#ifndef CCM_CONSTINIT
	#ifdef __cpp_constinit
		#define CCM_CONSTINIT constinit
	#elif CCM_HAS_ATTR(__require_constant_initialization__)
		#define CCM_CONSTINIT __attribute__((__require_constant_initialization__))
	#elif defined(CCMATH_COMPILER_GCC) && CCMATH_COMPILER_GCC_VER_MAJOR >= 10
		#define CCM_CONSTINIT __constinit
	#else
		#define CCM_CONSTINIT
	#endif
#endif
