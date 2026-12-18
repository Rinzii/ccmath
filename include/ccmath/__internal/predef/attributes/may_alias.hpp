#pragma once

#include "../has_attribute.hpp"

#ifndef CCM_ATTR_MAY_ALIAS
	#if CCM_HAS_ATTR(__may_alias__)
		#define CCM_ATTR_MAY_ALIAS __attribute__((__may_alias__))
	#else
		#define CCM_ATTR_MAY_ALIAS
	#endif
#endif
