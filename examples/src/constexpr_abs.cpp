/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "io.hpp"

#include <ccmath/ccmath.hpp>

namespace
{
	constexpr double kInput	   = -2.375;
	constexpr double kExpected = 2.375;
	static_assert(ccm::abs(kInput) == kExpected);
} // namespace

int main()
{
	ccm::examples::banner("constexpr abs");

	constexpr auto compiled = ccm::abs(kInput);
	volatile double input	= kInput;
	const auto runtime		= ccm::abs(input);

	ccm::examples::print_row("input", kInput);
	ccm::examples::print_row("constexpr result", compiled);
	ccm::examples::print_row("runtime result", runtime);
	ccm::examples::print_row("expected", kExpected);

	return compiled == runtime && compiled == kExpected ? 0 : 1;
}
