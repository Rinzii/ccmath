/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../version.hpp"
#include "../predef/has_attribute.hpp"
#include "configuration.hpp"

#define CCMATH_ABI_NAMESPACE CCM_DETAIL_ABI_JOIN(abi_v, CCMATH_ABI_VERSION)

#define CCM_BEGIN_NAMESPACE                                                                                                                                    \
	namespace ccm                                                                                                                                              \
	{                                                                                                                                                          \
		inline namespace CCMATH_ABI_NAMESPACE                                                                                                                  \
		{                                                                                                                                                      \
			inline namespace CCMATH_CONFIG_NAMESPACE                                                                                                           \
			{
#define CCM_END_NAMESPACE                                                                                                                                      \
	}                                                                                                                                                          \
	}                                                                                                                                                          \
	}

#if CCM_HAS_CPP_ATTR(gnu::visibility) && !defined(_WIN32)
	#define CCM_DETAIL_HIDDEN [[gnu::visibility("hidden")]]
#else
	#define CCM_DETAIL_HIDDEN
#endif

#define CCM_DETAIL_RELEASE_IMPL(major, minor, patch) impl_v##major##_##minor##_##patch
#define CCM_DETAIL_RELEASE(major, minor, patch)		 CCM_DETAIL_RELEASE_IMPL(major, minor, patch)
#define CCM_DETAIL_IMPL_NAMESPACE					 CCM_DETAIL_RELEASE(CCMATH_VERSION_MAJOR, CCMATH_VERSION_MINOR, CCMATH_VERSION_PATCH)

#define CCM_BEGIN_INTERNAL_NAMESPACE                                                                                                                           \
	CCM_BEGIN_NAMESPACE                                                                                                                                        \
		namespace CCM_DETAIL_HIDDEN _internal                                                                                                                  \
		{                                                                                                                                                      \
			inline namespace CCM_DETAIL_IMPL_NAMESPACE                                                                                                         \
			{
#define CCM_END_INTERNAL_NAMESPACE                                                                                                                             \
	}                                                                                                                                                          \
	}                                                                                                                                                          \
	CCM_END_NAMESPACE

#if defined(CCMATH_EXPECTED_CONFIG_NAMESPACE) || (defined(_MSC_VER) && defined(_WIN32))
	#define CCM_DETAIL_ABI_STRING_IMPL(name) #name
	#define CCM_DETAIL_ABI_STRING(name)		 CCM_DETAIL_ABI_STRING_IMPL(name)

	#ifdef CCMATH_EXPECTED_CONFIG_NAMESPACE
static_assert(
	[]()
	{
		const char * actual	  = CCM_DETAIL_ABI_STRING(CCMATH_CONFIG_NAMESPACE);
		const char * expected = CCM_DETAIL_ABI_STRING(CCMATH_EXPECTED_CONFIG_NAMESPACE);
		while (*actual && *actual == *expected)
		{
			++actual;
			++expected;
		}

		return *actual == *expected;
	}(),
	"CCMath configuration mismatch: expected " CCM_DETAIL_ABI_STRING(CCMATH_EXPECTED_CONFIG_NAMESPACE) ", got " CCM_DETAIL_ABI_STRING(CCMATH_CONFIG_NAMESPACE));
	#endif

	#if defined(_MSC_VER) && defined(_WIN32)
		#pragma detect_mismatch("CCMath.ABI", CCM_DETAIL_ABI_STRING(CCMATH_ABI_NAMESPACE))
		#pragma detect_mismatch("CCMath.configuration", CCM_DETAIL_ABI_STRING(CCMATH_CONFIG_NAMESPACE))
	#endif

	#undef CCM_DETAIL_ABI_STRING
	#undef CCM_DETAIL_ABI_STRING_IMPL
#endif
