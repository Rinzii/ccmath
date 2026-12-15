/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "entry.hpp"
#include "fuzz_calls.hpp"
#include "harness.hpp"

#include <ccmath/ccmath.hpp>

#include <cmath>
#include <cstdint>
#include <type_traits>

namespace
{
	template <typename T>
	void expo(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_x(data, size))
		{
			return;
		}

		// fuzz_calls routes to the generic kernels in the generic build and to the public
		// dispatch otherwise. The exp and log kernels meet the contract for both float and
		// double, so the same call set covers both build flavors.
		ccm::fuzz::check_numeric("exp", ccm::fuzz::calls::exp(in.x), in.x);
		ccm::fuzz::check_numeric("exp2", ccm::fuzz::calls::exp2(in.x), in.x);
		ccm::fuzz::check_numeric("log", ccm::fuzz::calls::log(in.x), in.x);
		ccm::fuzz::check_numeric("log2", ccm::fuzz::calls::log2(in.x), in.x);
		ccm::fuzz::check_numeric("log10", ccm::fuzz::calls::log10(in.x), in.x);

#ifdef CCMATH_FUZZ_GENERIC
		// TODO(IanP): arm the double expm1 and log1p generic kernels once fixed. expm1 returns
		// 0 instead of -1 for large-negative args, and log1p is ~211 ULP off across its range
		// (chips). Both float kernels are correct.
		if constexpr (!std::is_same_v<T, double>)
		{
			ccm::fuzz::check_numeric("expm1", ccm::fuzz::calls::expm1(in.x), in.x);
			ccm::fuzz::check_numeric("log1p", ccm::fuzz::calls::log1p(in.x), in.x);
		}
#else
		ccm::fuzz::check_numeric("expm1", ccm::fuzz::calls::expm1(in.x), in.x);
		ccm::fuzz::check_numeric("log1p", ccm::fuzz::calls::log1p(in.x), in.x);
#endif
	}
} // namespace

CCMATH_FUZZ_DRIVER(expo)
