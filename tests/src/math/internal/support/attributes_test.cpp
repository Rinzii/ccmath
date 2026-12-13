/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/predef/assume.hpp"
#include "ccmath/__internal/predef/attributes/gsl_suppress.hpp"
#include "ccmath/__internal/predef/has_attribute.hpp"

#if CCM_HAS_DECLSPEC_ATTR(ccm_unknown_declspec)
	#error "An unknown __declspec attribute was reported as supported."
#endif

#if defined(_MSC_VER) && (!CCM_HAS_DECLSPEC_ATTR(noalias) || !CCM_HAS_DECLSPEC_ATTR(noinline) || !CCM_HAS_DECLSPEC_ATTR(restrict))
	#error "Missing Microsoft function attributes."
#endif

#if defined(__has_declspec_attribute)
	#if CCM_HAS_DECLSPEC_ATTR(no_sanitize_address) != __has_declspec_attribute(no_sanitize_address)
		#error "The compiler's __declspec probe must take precedence."
	#endif
#elif defined(_MSC_VER)
static_assert(CCM_HAS_DECLSPEC_ATTR(no_sanitize_address) == (_MSC_VER >= 1928));
static_assert(!CCM_HAS_DECLSPEC_ATTR(pure));
#endif

static_assert(
	[]() constexpr
	{
		CCM_ASSUME(true);
		CCM_SUPPRESS("26440") return true;
	}());
