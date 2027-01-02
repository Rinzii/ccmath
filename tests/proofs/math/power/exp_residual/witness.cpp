// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <limits>

namespace
{
	double observed_dx, fast_z, accurate_hi, accurate_lo;
	bool accepted_fast;
} // namespace

#include "observed.hpp"

namespace kernel = ccm::_internal::gen::impl::internal::impl;

static_assert(!kernel::pow_uses_runtime_fma());

bool check_first_reduction()
{
	constexpr auto & reciprocals = ccm::_internal::support::constants::RD;
	constexpr double width		 = 1.0 / static_cast<double>(std::size(reciprocals));
	constexpr double ulp		 = std::numeric_limits<double>::epsilon();

	for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
	{
		if (std::fesetround(mode) != 0)
		{
			return false;
		}

		for (std::size_t bucket = 0; bucket < std::size(reciprocals); ++bucket)
		{
			const double left = 1.0 + static_cast<double>(bucket) * width;

			for (double offset : {0.0, ulp, width / 2, width - ulp})
			{
				const double mantissa = left + offset;
				const double expected = std::fma(reciprocals[bucket], mantissa, -1.0);
				observed_dx			  = std::numeric_limits<double>::quiet_NaN();
				static_cast<void>(kernel::pow_kernel(2 * mantissa, 0.25, 0));

				const auto sum = ccm::_internal::types::exact_add(1.0, observed_dx);
				if (observed_dx != expected || (sum.hi - 1.0) + sum.lo != expected)
				{
					std::cerr << "Reduction failed at " << std::hexfloat << mantissa << " in rounding mode " << mode << '\n';
					return false;
				}
			}
		}
	}

	return std::fesetround(FE_TONEAREST) == 0;
}

int main()
{
	using ccm::_internal::gen::impl::pow_impl;
	volatile double base = 8.0;
	volatile double y	 = 0x1.aaaaaaaaaaaabp-7;
	static_cast<void>(pow_impl(base, y));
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
	if (!accepted_fast || fast_z != 0x1.0000000008p-1 || accurate_hi != fast_z || accurate_lo != 0.0)
	{
		return 1;
	}

	return check_first_reduction() ? 0 : 1;
}
