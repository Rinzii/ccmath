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
	void fmanip(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_xy_i(data, size))
		{
			return;
		}

		ccm::fuzz::check_numeric("copysign", ccm::copysign(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_numeric("nextafter", ccm::nextafter(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_numeric("nexttoward", ccm::nexttoward(in.x, static_cast<long double>(in.y)), in.x, in.y);
		ccm::fuzz::check_numeric("scalbn", ccm::scalbn(in.x, in.i), in.x, T{}, T{}, in.i);
		ccm::fuzz::check_numeric("ldexp", ccm::ldexp(in.x, in.i), in.x, T{}, T{}, in.i);

		ccm::fuzz::check_frexp(in.x);
		ccm::fuzz::check_modf(in.x);

		ccm::fuzz::check_exact("ilogb", ccm::ilogb(in.x), std::ilogb(in.x), in.x);
		ccm::fuzz::check_numeric("logb", ccm::logb(in.x), in.x);
	}
} // namespace

CCMATH_FUZZ_DRIVER_ALL_TYPES(fmanip)
