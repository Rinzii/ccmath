#pragma once

#include "../has_attribute.hpp"

#ifndef CCM_ATTR_FLATTEN
	#if CCM_HAS_ATTR(__flatten__)
		#define CCM_ATTR_FLATTEN __attribute__((__flatten__))
	#else
		#define CCM_ATTR_FLATTEN
	#endif
#endif
