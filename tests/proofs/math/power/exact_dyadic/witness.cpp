/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <ccmath/math/power/pow.hpp>

#include <cfenv>
#include <cstdio>
#include <initializer_list>
#include <limits>

int main()
{
	static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);
	volatile double base	 = 81.0;
	volatile double exponent = 0.75;
	const int saved			 = std::fegetround();
	bool correct			 = true;

	for (const auto mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
	{
		if (std::fesetround(mode) != 0 || std::fegetround() != mode)
		{
			return 2;
		}

		const double result	 = ccm::pow<double>(base, exponent);
		const double generic = ccm::_internal::gen::pow_gen<double>(base, exponent);
		const char * name	 = mode == FE_TONEAREST ? "nearest" : mode == FE_UPWARD ? "upward" : mode == FE_DOWNWARD ? "downward" : "toward zero";
		std::printf("%s: public=%a generic=%a expected=%a\n", name, result, generic, 27.0);
		correct = correct && result == 27.0 && generic == 27.0;
	}

	if (std::fesetround(saved) != 0)
	{
		return 2;
	}

	return correct ? 0 : 1;
}
