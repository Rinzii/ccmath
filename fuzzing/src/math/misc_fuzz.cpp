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

#include <cstdint>

namespace
{
	template <typename T>
	void misc(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_xyz(data, size))
		{
			return;
		}

		ccm::fuzz::check_numeric("lerp", ccm::lerp(in.x, in.y, in.z), in.x, in.y, in.z);
		ccm::fuzz::check_numeric("tgamma", ccm::gamma(in.x), in.x);
		ccm::fuzz::check_numeric("lgamma", ccm::lgamma(in.x), in.x);
	}
} // namespace

CCMATH_FUZZ_DRIVER(misc)
