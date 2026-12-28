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
#include "fuzz_calls.hpp"
#include "harness.hpp"

#include <ccmath/ccmath.hpp>

#include <cstdint>

namespace
{
	template <typename T>
	void power(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_xy(data, size))
		{
			return;
		}

		ccm::fuzz::check_numeric("sqrt", ccm::fuzz::calls::sqrt(in.x), in.x);
		ccm::fuzz::check_numeric("cbrt", ccm::fuzz::calls::cbrt(in.x), in.x);
		ccm::fuzz::check_numeric("hypot", ccm::fuzz::calls::hypot(in.x, in.y), in.x, in.y);

		ccm::fuzz::check_numeric("pow", ccm::fuzz::calls::pow(in.x, in.y), in.x, in.y);
	}

	void power_long_double(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<long double> in;
		if (!in.load_xy(data, size))
		{
			return;
		}

		ccm::fuzz::check_numeric("pow", ccm::fuzz::calls::pow(in.x, in.y), in.x, in.y);
	}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const * data, size_t size)
{
	power<float>(data, size);
	power<double>(data, size);
	power_long_double(data, size);
	return 0;
}
