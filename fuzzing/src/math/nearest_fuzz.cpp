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
#include "harness.hpp"

#include <ccmath/ccmath.hpp>

#include <cmath>
#include <cstdint>

namespace
{
	template <typename T>
	void nearest(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_x(data, size))
		{
			return;
		}

		ccm::fuzz::check_numeric("floor", ccm::floor(in.x), in.x);
		ccm::fuzz::check_numeric("trunc", ccm::trunc(in.x), in.x);
		ccm::fuzz::check_numeric("nearbyint", ccm::nearbyint(in.x), in.x);
		ccm::fuzz::check_numeric("ceil", ccm::ceil(in.x), in.x);
		ccm::fuzz::check_numeric("round", ccm::round(in.x), in.x);
		ccm::fuzz::check_numeric("rint", ccm::rint(in.x), in.x);
	}
} // namespace

CCMATH_FUZZ_DRIVER_ALL_TYPES(nearest)
