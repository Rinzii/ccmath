// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "observed.hpp"

int main()
{
	using ccm::_internal::gen::impl::pow_impl;
	volatile double base = 8.0;
	volatile double y	 = 0x1.aaaaaaaaaaaabp-7;
	(void)pow_impl(base, y);
	if (fast_z != 0x1.0000000000001p-1 || !accepted_fast || accurate_hi != 0.0)
	{
		return 1;
	}

	y = 0x1.5556aaaaaaaabp+7;
	if (pow_impl(base, y) != 0x1.0163da9fb338fp+512 || fast_z != 0x1.0000000004p-1 || !accepted_fast || accurate_hi != 0.0)
	{
		return 1;
	}

	// The scale guard, rather than a fortuitous Ziv rejection, forces the accurate evaluation.
	y = 0x1.5558aaaaaaaabp+8;
	static_cast<void>(pow_impl(base, y));
	return accepted_fast && fast_z == 0x1.0000000008p-1 && accurate_hi == fast_z && accurate_lo == 0.0 ? 0 : 1;
}
