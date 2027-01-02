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
#include "ccmath/__internal/predef/attributes/cold.hpp"
#include "ccmath/__internal/predef/attributes/constinit.hpp"
#include "ccmath/__internal/predef/attributes/flatten.hpp"
#include "ccmath/__internal/predef/attributes/gpu_device.hpp"
#include "ccmath/__internal/predef/attributes/gpu_host_device.hpp"
#include "ccmath/__internal/predef/attributes/gsl_suppress.hpp"
#include "ccmath/__internal/predef/attributes/hot.hpp"
#include "ccmath/__internal/predef/attributes/lifetimebound.hpp"
#include "ccmath/__internal/predef/attributes/may_alias.hpp"
#include "ccmath/__internal/predef/attributes/must_tail.hpp"
#include "ccmath/__internal/predef/attributes/no_debug.hpp"
#include "ccmath/__internal/predef/attributes/no_unique_address.hpp"
#include "ccmath/__internal/predef/attributes/optnone.hpp"
#include "ccmath/__internal/predef/attributes/trivial_abi.hpp"
#include "ccmath/__internal/predef/attributes/vector_pcs.hpp"
#include "ccmath/__internal/predef/has_attribute.hpp"
#include "ccmath/__internal/predef/likely.hpp"
#include "ccmath/__internal/predef/loop_unroll.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"

#include <type_traits>

#if CCM_HAS_DECLSPEC_ATTR(ccm_unknown_declspec)
	#error "An unknown __declspec attribute was reported as supported."
#endif

#if defined(_MSC_VER) && (!CCM_HAS_DECLSPEC_ATTR(noalias) || !CCM_HAS_DECLSPEC_ATTR(noinline) || !CCM_HAS_DECLSPEC_ATTR(restrict))
	#error "Missing Microsoft function attributes."
#endif

#ifdef __has_declspec_attribute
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

namespace
{
	struct EmptyTag
	{};

	struct CCM_ATTR_TRIVIAL_ABI TaggedValue
	{
		CCM_ATTR_NO_UNIQUE_ADDRESS EmptyTag tag;
		int value;
	};

	using AliasedInt CCM_ATTR_MAY_ALIAS = int;
	[[maybe_unused]] CCM_CONSTINIT TaggedValue initial{{}, 42};

	[[maybe_unused]] constexpr const int & get_value(const TaggedValue & tagged CCM_ATTR_LIFETIMEBOUND)
	{
		return tagged.value;
	}

	CCM_ATTR_VECTOR_PCS CCM_ATTR_FLATTEN constexpr int sum_squares(AliasedInt value)
	{
		int sum = 0;
		CCM_LOOP_UNROLL
		for (int i = 0; i < 4; ++i)
		{
			sum += value * value;
		}

		CCM_LOOP_NOUNROLL
		for (int i = 0; i < 2; ++i)
		{
			sum += value * value;
		}

		return sum;
	}

	template <typename T, typename = void>
	struct AcceptsBranchHint : std::false_type
	{};

	template <typename T>
	struct AcceptsBranchHint<T, std::void_t<decltype(CCM_LIKELY(T{})), decltype(CCM_UNLIKELY(T{}))>> : std::true_type
	{};

	static_assert(AcceptsBranchHint<bool>::value);
	static_assert(!AcceptsBranchHint<int>::value);
	static_assert(!AcceptsBranchHint<int *>::value);
	static_assert(!AcceptsBranchHint<std::true_type>::value);
	static_assert(CCM_LIKELY(sum_squares(2) == 24));
	static_assert(!CCM_UNLIKELY(sum_squares(0) != 0));
	static_assert(
		[]() constexpr
		{
			int evaluations = 0;
			return CCM_LIKELY(++evaluations == 1) && CCM_UNLIKELY(++evaluations == 2) && evaluations == 2;
		}());

	CCM_ATTR_HOT CCM_NODEBUG int tail_target(int value)
	{
		return value + 1;
	}

	[[maybe_unused]] CCM_ATTR_COLD CCM_ATTR_OPTNONE int tail_caller(int value)
	{
		CCM_ATTR_MUST_TAIL return tail_target(value);
	}

	CCM_GPU_HOST_DEVICE constexpr int device_identity(int value)
	{
		return value;
	}

	[[maybe_unused]] CCM_GPU_DEVICE int device_caller(int value)
	{
		return device_identity(value);
	}

	static_assert(device_identity(42) == 42);
} // namespace
