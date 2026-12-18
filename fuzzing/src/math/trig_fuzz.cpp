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

namespace
{
	template <typename T>
	void trig(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_xy(data, size))
		{
			return;
		}

#ifndef CCMATH_FUZZ_GENERIC
		// Public-dispatch build: sin / cos / tan are differential-tested against libm.
		ccm::fuzz::check_numeric("sin", ccm::fuzz::calls::sin(in.x), in.x);
		ccm::fuzz::check_numeric("cos", ccm::fuzz::calls::cos(in.x), in.x);
		ccm::fuzz::check_numeric("tan", ccm::fuzz::calls::tan(in.x), in.x);
#endif
		// TODO(IanP): arm sin / cos / tan in the generic build once the trig kernel overhaul
		// chip lands. The double kernel is only float-grade (sin(1.5) is off by ~1.5e7 ulp),
		// large-argument reduction collapses to multiples of pi/8 in both precisions, and
		// sin / tan return the wrong sign of zero.

		// Inverse trig has no generic kernel yet, so it always exercises the public dispatch.
		ccm::fuzz::check_numeric("asin", ccm::fuzz::calls::asin(in.x), in.x);
		ccm::fuzz::check_numeric("acos", ccm::fuzz::calls::acos(in.x), in.x);
		ccm::fuzz::check_numeric("atan", ccm::fuzz::calls::atan(in.x), in.x);
		ccm::fuzz::check_numeric("atan2", ccm::fuzz::calls::atan2(in.x, in.y), in.x, in.y);
	}
} // namespace

CCMATH_FUZZ_DRIVER(trig)
