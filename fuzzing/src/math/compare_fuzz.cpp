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
	void compare(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_xy(data, size))
		{
			return;
		}

		using ccm::fuzz::check_exact;
		check_exact("fpclassify", ccm::fpclassify(in.x), std::fpclassify(in.x), in.x);
		check_exact("isfinite", ccm::isfinite(in.x), std::isfinite(in.x), in.x);
		check_exact("isinf", ccm::isinf(in.x), std::isinf(in.x), in.x);
		check_exact("isnan", ccm::isnan(in.x), std::isnan(in.x), in.x);
		check_exact("isnormal", ccm::isnormal(in.x), std::isnormal(in.x), in.x);
		check_exact("signbit", ccm::signbit(in.x), std::signbit(in.x), in.x);

		check_exact("isgreater", ccm::isgreater(in.x, in.y), std::isgreater(in.x, in.y), in.x, in.y);
		check_exact("isgreaterequal", ccm::isgreaterequal(in.x, in.y), std::isgreaterequal(in.x, in.y), in.x, in.y);
		check_exact("isless", ccm::isless(in.x, in.y), std::isless(in.x, in.y), in.x, in.y);
		check_exact("islessequal", ccm::islessequal(in.x, in.y), std::islessequal(in.x, in.y), in.x, in.y);
		check_exact("islessgreater", ccm::islessgreater(in.x, in.y), std::islessgreater(in.x, in.y), in.x, in.y);
		check_exact("isunordered", ccm::isunordered(in.x, in.y), std::isunordered(in.x, in.y), in.x, in.y);
	}
} // namespace

CCMATH_FUZZ_DRIVER_ALL_TYPES(compare)
