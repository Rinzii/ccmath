// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <ccmath/math/basic/remquo.hpp>

// Use a local quotient so the compiler can rule out the null pointer case that allows FPREM1.
extern "C" long double ccm_check_x87_remquo(long double x, long double y, int * q)
{
	int quotient			 = 0;
	const long double result = ccm::remquo(x, y, &quotient);
	*q						 = quotient;
	return result;
}
