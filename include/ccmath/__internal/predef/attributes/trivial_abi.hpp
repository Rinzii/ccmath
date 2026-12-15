#pragma once

#include "../has_attribute.hpp"

#ifndef CCM_ATTR_TRIVIAL_ABI
	#if CCM_HAS_ATTR(__trivial_abi__)
		#define CCM_ATTR_TRIVIAL_ABI __attribute__((__trivial_abi__))
	#else
		#define CCM_ATTR_TRIVIAL_ABI
	#endif
#endif
