// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <ccmath/ext/batch.hpp>

#include <cstddef>

namespace independent
{
	template <class T>
	void packed_remainders(int op, T * dst, const T * x, const T * y, int * quot, std::size_t n)
	{
		if (op == 0)
		{
			ccm::ext::batch::fmod(x, y, dst, n);
		}
		else if (op == 1)
		{
			ccm::ext::batch::remainder(x, y, dst, n);
		}
		else
		{
			ccm::ext::batch::remquo(x, y, dst, quot, n);
		}
	}

	template void packed_remainders(int, float *, const float *, const float *, int *, std::size_t);
	template void packed_remainders(int, double *, const double *, const double *, int *, std::size_t);
	template void packed_remainders(int, long double *, const long double *, const long double *, int *, std::size_t);
} // namespace independent
