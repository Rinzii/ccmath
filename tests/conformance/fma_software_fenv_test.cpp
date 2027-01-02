/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/conformance_suite.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <ccmath/__internal/support/fp/fma.hpp>
#include <ccmath/ccmath.hpp>

#include <cerrno>
#include <cmath>
#include <limits>

namespace
{
	using ccm::test::runtime_value;

	template <typename T>
	void consume(T value)
	{
		[[maybe_unused]] volatile T sink = value;
	}
} // namespace

TEST(CcmathSoftwareFmaFenvTests, InvalidFlagsMatchStd)
{
	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::fmaf(runtime_value(0.0F), runtime_value(std::numeric_limits<float>::infinity()), runtime_value(1.0F)));
		},
		[]
		{
			consume(std::fmaf(runtime_value(0.0F), runtime_value(std::numeric_limits<float>::infinity()), runtime_value(1.0F)));
		},
		FE_INVALID);

	ccm::test::ExpectFenvFlagsMatchStd(
		[]
		{
			consume(ccm::fma(runtime_value(0.0), runtime_value(std::numeric_limits<double>::infinity()), runtime_value(1.0)));
		},
		[]
		{
			consume(std::fma(runtime_value(0.0), runtime_value(std::numeric_limits<double>::infinity()), runtime_value(1.0)));
		},
		FE_INVALID);
}

namespace
{
	template <typename T>
	void check_quiet_nan_addend()
	{
		using namespace ccm::_internal::support::fenv;
		constexpr bool signal = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
		constexpr bool report = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;

		ccm::test::ScopedFenvEnvironment env;
		ASSERT_TRUE(env.active());
		const T inf		  = std::numeric_limits<T>::infinity();
		const T nan		  = std::numeric_limits<T>::quiet_NaN();
		const auto verify = [&](T x, T y, bool invalid, bool software)
		{
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const int saved = errno;
			errno			= 0;
			const T result	= software ? ccm::_internal::support::fp::public_fma<T>(runtime_value(x), runtime_value(y), runtime_value(nan))
									   : ccm::fma(runtime_value(x), runtime_value(y), runtime_value(nan));
			const int error = errno;
			errno			= saved;
			const int flags = ccm::test::CurrentFenvExceptions();
			EXPECT_TRUE(std::isnan(result));
			EXPECT_EQ(flags & FE_INVALID, invalid && signal ? FE_INVALID : 0);
			EXPECT_EQ(error, invalid && report ? EDOM : 0);
		};

		for (bool software : {false, true})
		{
			verify(T{0}, inf, true, software);
			verify(inf, T{0}, true, software);
			verify(T{1}, inf, false, software);
			verify(T{0}, T{1}, false, software);
		}
	}
} // namespace

TEST(CcmathSoftwareFmaFenvTests, InvalidFlagWithQuietNanAddend)
{
	// The native invalid-product result can depend on CPU dispatch.
	check_quiet_nan_addend<float>();
	check_quiet_nan_addend<double>();
	check_quiet_nan_addend<long double>();
}

TEST(CcmathSoftwareFmaFenvTests, QuietKernelLeavesInvalidClear)
{
	ccm::test::ExpectFenvFlags(
		[]
		{
			using ccm::_internal::support::fp::generic_fma;
			const double inf = runtime_value(std::numeric_limits<double>::infinity());
			consume(generic_fma(inf, runtime_value(0.0), runtime_value(std::numeric_limits<double>::quiet_NaN())));
			consume(generic_fma(runtime_value(0.0), inf, runtime_value(1.0)));
			consume(generic_fma(inf, runtime_value(1.0), -inf));
			consume(generic_fma(runtime_value(std::numeric_limits<double>::signaling_NaN()), runtime_value(1.0), runtime_value(1.0)));
		},
		0,
		FE_INVALID);
}

TEST(CcmathSoftwareFmaFenvTests, RangeFlagsMatchStdAllModes)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
			ccm::test::ForceRoundingMode force(mode);
			ASSERT_TRUE(force);

			ccm::test::ExpectFenvFlagsMatchStd(
				[]
				{
					consume(ccm::fmaf(runtime_value(std::numeric_limits<float>::max()), runtime_value(2.0F), runtime_value(std::numeric_limits<float>::max())));
				},
				[]
				{
					consume(std::fmaf(runtime_value(std::numeric_limits<float>::max()), runtime_value(2.0F), runtime_value(std::numeric_limits<float>::max())));
				},
				FE_OVERFLOW | FE_INEXACT);

			ccm::test::ExpectFenvFlagsMatchStd(
				[]
				{
					consume(ccm::fmaf(runtime_value(std::numeric_limits<float>::denorm_min()), runtime_value(0.5F), runtime_value(0.0F)));
				},
				[]
				{
					consume(std::fmaf(runtime_value(std::numeric_limits<float>::denorm_min()), runtime_value(0.5F), runtime_value(0.0F)));
				},
				FE_UNDERFLOW | FE_INEXACT);

			ccm::test::ExpectFenvFlagsMatchStd(
				[]
				{
					consume(ccm::fma(runtime_value(std::numeric_limits<double>::max()), runtime_value(2.0), runtime_value(std::numeric_limits<double>::max())));
				},
				[]
				{
					consume(std::fma(runtime_value(std::numeric_limits<double>::max()), runtime_value(2.0), runtime_value(std::numeric_limits<double>::max())));
				},
				FE_OVERFLOW | FE_INEXACT);

			ccm::test::ExpectFenvFlagsMatchStd(
				[]
				{
					consume(ccm::fma(runtime_value(std::numeric_limits<double>::denorm_min()), runtime_value(0.5), runtime_value(0.0)));
				},
				[]
				{
					consume(std::fma(runtime_value(std::numeric_limits<double>::denorm_min()), runtime_value(0.5), runtime_value(0.0)));
				},
				FE_UNDERFLOW | FE_INEXACT);
		});
}

TEST(CcmathSoftwareFmaFenvTests, InexactFlagsMatchStdAllModes)
{
	ccm::test::ForEachRoundingModeOrSkip(
		[&](int mode)
		{
			ccm::test::ForceRoundingMode force(mode);
			ASSERT_TRUE(force);

			ccm::test::ExpectFenvFlagsMatchStd(
				[]
				{
					consume(ccm::fmaf(runtime_value(0.1F), runtime_value(0.1F), runtime_value(0.0F)));
				},
				[]
				{
					consume(std::fmaf(runtime_value(0.1F), runtime_value(0.1F), runtime_value(0.0F)));
				},
				FE_INEXACT);

			ccm::test::ExpectFenvFlagsMatchStd(
				[]
				{
					consume(ccm::fma(runtime_value(0.1), runtime_value(0.1), runtime_value(0.0)));
				},
				[]
				{
					consume(std::fma(runtime_value(0.1), runtime_value(0.1), runtime_value(0.0)));
				},
				FE_INEXACT);
		});
}
