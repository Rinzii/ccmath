#pragma once

#include <ccmath/version.hpp>

#ifdef CCM_TEST_ABI_VERSION
	#undef CCMATH_ABI_VERSION
	#define CCMATH_ABI_VERSION CCM_TEST_ABI_VERSION
#endif

#ifdef CCM_TEST_OTHER_RELEASE
	#if CCMATH_VERSION_PATCH == 0
		#undef CCMATH_VERSION_PATCH
		#define CCMATH_VERSION_PATCH 1
	#else
		#undef CCMATH_VERSION_PATCH
		#define CCMATH_VERSION_PATCH 0
	#endif
#endif
