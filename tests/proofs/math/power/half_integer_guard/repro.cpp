/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/math/power/pow.hpp"

#include <limits>

static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::radix == 2 && std::numeric_limits<double>::digits == 53 &&
			  std::numeric_limits<double>::max_exponent == 1024 && std::numeric_limits<double>::min_exponent == -1021);
static_assert(ccm::pow(-2.0, 3.0) == -8.0);
static_assert(ccm::pow(4.0, -1.5) == 0.125);
static_assert(ccm::pow(4.0, 1.5) == 8.0);

constexpr bool even_power_of_minus_one(double exponent)
{
	return ccm::_internal::gen::pow_gen(-1.0, exponent) == 1.0 && ccm::pow(-1.0, exponent) == 1.0;
}

// These adjacent even integers straddle the overflow boundary for doubling.
static_assert(even_power_of_minus_one(0x1.fffffffffffffp1022));
static_assert(even_power_of_minus_one(-0x1.fffffffffffffp1022));
static_assert(even_power_of_minus_one(0x1p1023));
static_assert(even_power_of_minus_one(-0x1p1023));
static_assert(even_power_of_minus_one(0x1.fffffffffffffp1023));
static_assert(even_power_of_minus_one(-0x1.fffffffffffffp1023));
