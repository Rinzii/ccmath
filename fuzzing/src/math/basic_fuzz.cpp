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

#include <ccmath/__internal/support/fp/cast.hpp>
#include <ccmath/__internal/support/fp/ops/add.hpp>
#include <ccmath/__internal/support/fp/ops/mul.hpp>
#include <ccmath/__internal/support/fp/ops/sub.hpp>
#include <ccmath/ccmath.hpp>

#include <cmath>
#include <cstdint>
#include <type_traits>

namespace
{
	template <typename T>
	void basic(std::uint8_t const * data, size_t size)
	{
		ccm::fuzz::Inputs<T> in;
		if (!in.load_xyz(data, size))
		{
			return;
		}

		namespace fp = ccm::_internal::support::fp;
		ccm::fuzz::check_numeric("add", fp::op::add<T>(in.x, in.y), in.x, in.y, T{}, 0, 0);
		ccm::fuzz::check_numeric("sub", fp::op::sub<T>(in.x, in.y), in.x, in.y, T{}, 0, 0);
		ccm::fuzz::check_numeric("mul", fp::op::mul<T>(in.x, in.y), in.x, in.y, T{}, 0, 0);

		using Destination = std::conditional_t<std::is_same_v<T, float>, double, float>;
		ccm::fuzz::check_conversion(in.x, fp::cast<Destination>(in.x));

		ccm::fuzz::check_numeric("fabs", ccm::fabs(in.x), in.x);
		ccm::fuzz::check_numeric("fdim", ccm::fdim(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_numeric("fma", ccm::fma(in.x, in.y, in.z), in.x, in.y, in.z);
		ccm::fuzz::check_numeric("fmod", ccm::fmod(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_numeric("max", ccm::max(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_numeric("min", ccm::min(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_numeric("remainder", ccm::remainder(in.x, in.y), in.x, in.y);
		ccm::fuzz::check_remquo(in.x, in.y);
	}
} // namespace

CCMATH_FUZZ_DRIVER(basic)
