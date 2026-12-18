#pragma once

#include "../has_attribute.hpp"

#ifndef CCM_ATTR_LIFETIMEBOUND
	#if CCM_HAS_CPP_ATTR(clang::lifetimebound)
		#define CCM_ATTR_LIFETIMEBOUND [[clang::lifetimebound]]
	#elif CCM_HAS_CPP_ATTR(msvc::lifetimebound)
		#define CCM_ATTR_LIFETIMEBOUND [[msvc::lifetimebound]]
	#else
		#define CCM_ATTR_LIFETIMEBOUND
	#endif
#endif
