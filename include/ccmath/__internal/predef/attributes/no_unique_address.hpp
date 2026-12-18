#pragma once

#include "../has_attribute.hpp"

#ifndef CCM_ATTR_NO_UNIQUE_ADDRESS
	#if CCM_HAS_CPP_ATTR(msvc::no_unique_address)
		#define CCM_ATTR_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
	#elif CCM_HAS_CPP_ATTR(no_unique_address)
		#define CCM_ATTR_NO_UNIQUE_ADDRESS [[no_unique_address]]
	#else
		#define CCM_ATTR_NO_UNIQUE_ADDRESS
	#endif
#endif
