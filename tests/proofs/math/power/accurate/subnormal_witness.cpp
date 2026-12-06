// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "ccmath/math/power/__pow/pow_impl.hpp"

#include <cstdio>

int main()
{
	volatile double x = 0x1.c8e4882d12353p-978;
	volatile double y = 0x1.19a199999999ap+0;
	const double got  = ccm::_internal::gen::impl::pow_impl(x, y);
	std::printf("generic=%a nearest=0x1p-1074\n", got);
	return got == 0x1p-1074 ? 0 : 1;
}
