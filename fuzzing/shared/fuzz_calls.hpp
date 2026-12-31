/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include <ccmath/ccmath.hpp>

#include <limits>

#ifdef CCMATH_FUZZ_GENERIC
	#include "ccmath/math/expo/__exp/kernel.hpp"
	#include "ccmath/math/expo/__exp2/kernel.hpp"
	#include "ccmath/math/expo/__expm1/kernel.hpp"
	#include "ccmath/math/expo/__log/kernel.hpp"
	#include "ccmath/math/expo/__log10/kernel.hpp"
	#include "ccmath/math/expo/__log1p/kernel.hpp"
	#include "ccmath/math/expo/__log2/kernel.hpp"
	#include "ccmath/math/power/__cbrt/kernel.hpp"
	#include "ccmath/math/power/__hypot/kernel.hpp"
	#include "ccmath/math/power/__pow/kernel.hpp"
	#include "ccmath/math/power/__sqrt/kernel.hpp"
	#include "ccmath/math/trig/__cos/kernel.hpp"
	#include "ccmath/math/trig/__sin/kernel.hpp"
	#include "ccmath/math/trig/__tan/kernel.hpp"
#endif

namespace ccm::fuzz::calls
{
#ifdef CCMATH_FUZZ_GENERIC
	// Some kernels assume the public overload has already handled infinities and NaNs.
	template <typename T>
	bool kernel_domain_finite(T x)
	{
		return x == x && x != std::numeric_limits<T>::infinity() && x != -std::numeric_limits<T>::infinity();
	}

	#define CCMATH_FUZZ_UNARY_CALL(name)                                                                                                                       \
		template <typename T>                                                                                                                                  \
		T name(T x)                                                                                                                                            \
		{                                                                                                                                                      \
			if (!kernel_domain_finite(x))                                                                                                                      \
			{                                                                                                                                                  \
				return ccm::name(x);                                                                                                                           \
			}                                                                                                                                                  \
			return ccm::_internal::gen::name##_gen(x);                                                                                                         \
		}
	#define CCMATH_FUZZ_UNARY_CALL_POSITIVE(name)                                                                                                              \
		template <typename T>                                                                                                                                  \
		T name(T x)                                                                                                                                            \
		{                                                                                                                                                      \
			if (!kernel_domain_finite(x) || !(x > T(0)))                                                                                                       \
			{                                                                                                                                                  \
				return ccm::name(x);                                                                                                                           \
			}                                                                                                                                                  \
			return ccm::_internal::gen::name##_gen(x);                                                                                                         \
		}
	#define CCMATH_FUZZ_UNARY_CALL_ABOVE_NEG_ONE(name)                                                                                                         \
		template <typename T>                                                                                                                                  \
		T name(T x)                                                                                                                                            \
		{                                                                                                                                                      \
			if (!kernel_domain_finite(x) || !(x > T(-1)))                                                                                                      \
			{                                                                                                                                                  \
				return ccm::name(x);                                                                                                                           \
			}                                                                                                                                                  \
			return ccm::_internal::gen::name##_gen(x);                                                                                                         \
		}
	#define CCMATH_FUZZ_BINARY_CALL(name)                                                                                                                      \
		template <typename T>                                                                                                                                  \
		T name(T x, T y)                                                                                                                                       \
		{                                                                                                                                                      \
			if (!kernel_domain_finite(x) || !kernel_domain_finite(y))                                                                                          \
			{                                                                                                                                                  \
				return ccm::name(x, y);                                                                                                                        \
			}                                                                                                                                                  \
			return ccm::_internal::gen::name##_gen(x, y);                                                                                                      \
		}

	// The pow kernel owns its full special-case matrix, so it is fuzzed unfiltered.
	#define CCMATH_FUZZ_BINARY_CALL_COMPLETE(name)                                                                                                             \
		template <typename T>                                                                                                                                  \
		T name(T x, T y)                                                                                                                                       \
		{                                                                                                                                                      \
			return ccm::_internal::gen::name##_gen(x, y);                                                                                                      \
		}
#else
	#define CCMATH_FUZZ_UNARY_CALL(name)                                                                                                                       \
		template <typename T>                                                                                                                                  \
		T name(T x)                                                                                                                                            \
		{                                                                                                                                                      \
			return ccm::name(x);                                                                                                                               \
		}
	#define CCMATH_FUZZ_UNARY_CALL_POSITIVE(name)	   CCMATH_FUZZ_UNARY_CALL(name)
	#define CCMATH_FUZZ_UNARY_CALL_ABOVE_NEG_ONE(name) CCMATH_FUZZ_UNARY_CALL(name)
	#define CCMATH_FUZZ_BINARY_CALL(name)                                                                                                                      \
		template <typename T>                                                                                                                                  \
		T name(T x, T y)                                                                                                                                       \
		{                                                                                                                                                      \
			return ccm::name(x, y);                                                                                                                            \
		}
	#define CCMATH_FUZZ_BINARY_CALL_COMPLETE(name) CCMATH_FUZZ_BINARY_CALL(name)
#endif

	CCMATH_FUZZ_UNARY_CALL_POSITIVE(sqrt)
	CCMATH_FUZZ_UNARY_CALL(cbrt)
	CCMATH_FUZZ_BINARY_CALL_COMPLETE(pow)
	CCMATH_FUZZ_BINARY_CALL(hypot)

	CCMATH_FUZZ_UNARY_CALL(exp)
	CCMATH_FUZZ_UNARY_CALL(exp2)
	CCMATH_FUZZ_UNARY_CALL(expm1)
	CCMATH_FUZZ_UNARY_CALL_POSITIVE(log)
	CCMATH_FUZZ_UNARY_CALL_ABOVE_NEG_ONE(log1p)
	CCMATH_FUZZ_UNARY_CALL_POSITIVE(log2)
	CCMATH_FUZZ_UNARY_CALL_POSITIVE(log10)

	CCMATH_FUZZ_UNARY_CALL(sin)
	CCMATH_FUZZ_UNARY_CALL(cos)
	CCMATH_FUZZ_UNARY_CALL(tan)

	template <typename T>
	T asin(T x)
	{
		return ccm::asin(x);
	}

	template <typename T>
	T acos(T x)
	{
		return ccm::acos(x);
	}

	template <typename T>
	T atan(T x)
	{
		return ccm::atan(x);
	}

	template <typename T>
	T atan2(T x, T y)
	{
		return ccm::atan2(x, y);
	}

#undef CCMATH_FUZZ_UNARY_CALL
#undef CCMATH_FUZZ_UNARY_CALL_POSITIVE
#undef CCMATH_FUZZ_UNARY_CALL_ABOVE_NEG_ONE
#undef CCMATH_FUZZ_BINARY_CALL
#undef CCMATH_FUZZ_BINARY_CALL_COMPLETE
} // namespace ccm::fuzz::calls
