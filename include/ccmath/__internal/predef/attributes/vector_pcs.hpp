#pragma once

#include "../../config/arch/targets/arm.hpp"
#include "../has_attribute.hpp"

#ifndef CCM_ATTR_VECTOR_PCS
	#if defined(CCM_TARGET_ARCH_AARCH64) && defined(__linux__) && CCM_HAS_ATTR(__aarch64_vector_pcs__)
		#define CCM_ATTR_VECTOR_PCS __attribute__((__aarch64_vector_pcs__))
	#else
		#define CCM_ATTR_VECTOR_PCS
	#endif
#endif
