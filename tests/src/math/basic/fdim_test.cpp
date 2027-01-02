/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/std_compare.hpp"

#include <gtest/gtest.h>

#include <ccmath/ccmath.hpp>

#include <cerrno>
#include <cmath>
#include <limits>
#include <type_traits>

namespace
{

	using testing::TestWithParam;
	using testing::ValuesIn;

	template <typename T>
	void CheckFdimRuntime(int mode)
	{
		using Limits = std::numeric_limits<T>;
		using namespace ccm::_internal::support::fenv;
		constexpr bool reports_errno = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;

		volatile T zero	 = T{0};
		volatile T one	 = T{1};
		volatile T tiny	 = Limits::denorm_min();
		volatile T large = Limits::max();
		volatile T inf	 = Limits::infinity();
		ASSERT_TRUE(ccm::test::ClearFenvExceptions());
		ccm::test::ExpectFpEq(ccm::fdim(-zero, zero), T{0});
		ccm::test::ExpectFpEq(ccm::fdim(-one, one), T{0});
		ccm::test::ExpectFpEq(ccm::fdim(inf, inf), T{0});
		ccm::test::ExpectFpEq(ccm::fdim(-large, large), T{0});
		ccm::test::ExpectFpEq(ccm::fdim(tiny, zero), Limits::denorm_min());
		EXPECT_EQ(ccm::test::CurrentFenvExceptions() & (FE_INVALID | FE_OVERFLOW | FE_INEXACT), 0);

		const auto check_overflow = [&](T subtrahend, bool overflow, T expected)
		{
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const int saved_errno = errno;
			errno				  = 0;
			volatile T difference = ccm::fdim(large, subtrahend);
			const int observed	  = errno;
			errno				  = saved_errno;
			const int flags		  = ccm::test::CurrentFenvExceptions();
			ccm::test::ExpectFpEq<T>(difference, expected);
			EXPECT_EQ(observed, reports_errno && overflow ? ERANGE : 0);
			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				EXPECT_EQ(flags & (FE_OVERFLOW | FE_INEXACT), overflow ? FE_OVERFLOW | FE_INEXACT : FE_INEXACT);
			}
		};

		const bool saturates = mode == FE_DOWNWARD || mode == FE_TOWARDZERO;
		check_overflow(-large, true, saturates ? Limits::max() : Limits::infinity());
		check_overflow(-one, mode == FE_UPWARD, mode == FE_UPWARD ? Limits::infinity() : Limits::max());
	}

	template <typename T>
	struct FDimTestParams
	{
		T x{};
		T y{};
		T expected{};
	};

	const std::vector<FDimTestParams<double>> kFDimDoubleTestParams{
		{1.0, 1.0, std::fdim(1.0, 1.0)},
		{2.0, 2.0, std::fdim(2.0, 2.0)},
		{4.0, 4.0, std::fdim(4.0, 4.0)},
		{8.0, 8.0, std::fdim(8.0, 8.0)},
		{16.0, 16.0, std::fdim(16.0, 16.0)},
		{32.0, 32.0, std::fdim(32.0, 32.0)},

		{1.0, 0.0, std::fdim(1.0, 0.0)},
		{0.0, 1.0, std::fdim(0.0, 1.0)},
		{0.0, 0.0, std::fdim(0.0, 0.0)},
		{-1.0, 1.0, std::fdim(-1.0, 1.0)},
		{1.0, -1.0, std::fdim(1.0, -1.0)},
		{-1.0, -1.0, std::fdim(-1.0, -1.0)},

		// Edge cases
		{std::numeric_limits<double>::infinity(), 1.0, std::fdim(std::numeric_limits<double>::infinity(), 1.0)},
		{1.0, std::numeric_limits<double>::infinity(), std::fdim(1.0, std::numeric_limits<double>::infinity())},
		// fdim(inf, inf) is +0 by the standard, the host libm oracle is non-conformant on some platforms
		{std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), +0.0},
		{std::numeric_limits<double>::quiet_NaN(), 1.0, std::fdim(std::numeric_limits<double>::quiet_NaN(), 1.0)},
		{1.0, std::numeric_limits<double>::quiet_NaN(), std::fdim(1.0, std::numeric_limits<double>::quiet_NaN())},
		{std::numeric_limits<double>::max(),
		 std::numeric_limits<double>::max() - 1.0,
		 std::fdim(std::numeric_limits<double>::max(), std::numeric_limits<double>::max() - 1.0)},
		{-std::numeric_limits<double>::max(),
		 std::numeric_limits<double>::max(),
		 std::fdim(-std::numeric_limits<double>::max(), std::numeric_limits<double>::max())},
	};

	const std::vector<FDimTestParams<float>> kFDimFloatTestParams{
		{1.0F, 1.0F, std::fdim(1.0F, 1.0F)},
		{2.0F, 2.0F, std::fdim(2.0F, 2.0F)},
		{4.0F, 4.0F, std::fdim(4.0F, 4.0F)},
		{8.0F, 8.0F, std::fdim(8.0F, 8.0F)},
		{16.0F, 16.0F, std::fdim(16.0F, 16.0F)},
		{32.0F, 32.0F, std::fdim(32.0F, 32.0F)},

		{1.0F, 0.0F, std::fdim(1.0F, 0.0F)},
		{0.0F, 1.0F, std::fdim(0.0F, 1.0F)},
		{0.0F, 0.0F, std::fdim(0.0F, 0.0F)},
		{-1.0F, 1.0F, std::fdim(-1.0F, 1.0F)},
		{1.0F, -1.0F, std::fdim(1.0F, -1.0F)},
		{-1.0F, -1.0F, std::fdim(-1.0F, -1.0F)},

		// Edge cases
		{std::numeric_limits<float>::infinity(), 1.0F, std::fdim(std::numeric_limits<float>::infinity(), 1.0F)},
		{1.0F, std::numeric_limits<float>::infinity(), std::fdim(1.0F, std::numeric_limits<float>::infinity())},
		// fdim(inf, inf) is +0 by the standard, the host libm oracle is non-conformant on some platforms
		{std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(), +0.0F},
		{std::numeric_limits<float>::quiet_NaN(), 1.0F, std::fdim(std::numeric_limits<float>::quiet_NaN(), 1.0F)},
		{1.0F, std::numeric_limits<float>::quiet_NaN(), std::fdim(1.0F, std::numeric_limits<float>::quiet_NaN())},
		{std::numeric_limits<float>::max(),
		 std::numeric_limits<float>::max() - 1.0F,
		 std::fdim(std::numeric_limits<float>::max(), std::numeric_limits<float>::max() - 1.0F)},
		{-std::numeric_limits<float>::max(),
		 std::numeric_limits<float>::max(),
		 std::fdim(-std::numeric_limits<float>::max(), std::numeric_limits<float>::max())},
	};

	const std::vector<FDimTestParams<long double>> kFDimLongDoubleTestParams{
		{1.0L, 1.0L, std::fdim(1.0L, 1.0L)},
		{2.0L, 2.0L, std::fdim(2.0L, 2.0L)},
		{4.0L, 4.0L, std::fdim(4.0L, 4.0L)},
		{8.0L, 8.0L, std::fdim(8.0L, 8.0L)},
		{16.0L, 16.0L, std::fdim(16.0L, 16.0L)},
		{32.0L, 32.0L, std::fdim(32.0L, 32.0L)},

		{1.0L, 0.0L, std::fdim(1.0L, 0.0L)},
		{0.0L, 1.0L, std::fdim(0.0L, 1.0L)},
		{0.0L, 0.0L, std::fdim(0.0L, 0.0L)},
		{-1.0L, 1.0L, std::fdim(-1.0L, 1.0L)},
		{1.0L, -1.0L, std::fdim(1.0L, -1.0L)},
		{-1.0L, -1.0L, std::fdim(-1.0L, -1.0L)},

		// Edge cases
		{std::numeric_limits<long double>::infinity(), 1.0L, std::fdim(std::numeric_limits<long double>::infinity(), 1.0L)},
		{1.0L, std::numeric_limits<long double>::infinity(), std::fdim(1.0L, std::numeric_limits<long double>::infinity())},
		// fdim(inf, inf) is +0 by the standard, the host libm oracle is non-conformant on some platforms
		{std::numeric_limits<long double>::infinity(), std::numeric_limits<long double>::infinity(), +0.0L},
		{std::numeric_limits<long double>::quiet_NaN(), 1.0L, std::fdim(std::numeric_limits<long double>::quiet_NaN(), 1.0L)},
		{1.0L, std::numeric_limits<long double>::quiet_NaN(), std::fdim(1.0L, std::numeric_limits<long double>::quiet_NaN())},
		{std::numeric_limits<long double>::max(),
		 std::numeric_limits<long double>::max() - 1.0L,
		 std::fdim(std::numeric_limits<long double>::max(), std::numeric_limits<long double>::max() - 1.0L)},
		{-std::numeric_limits<long double>::max(),
		 std::numeric_limits<long double>::max(),
		 std::fdim(-std::numeric_limits<long double>::max(), std::numeric_limits<long double>::max())},
	};

} // namespace

TEST(CcmathBasicTests, FdimRuntimeBoundaries)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		CheckFdimRuntime<float>(mode);
		CheckFdimRuntime<double>(mode);
		CheckFdimRuntime<long double>(mode);
	}
}

class CcmathFDimDoubleTests : public TestWithParam<FDimTestParams<double>>
{};

class CcmathFDimFloatTests : public TestWithParam<FDimTestParams<float>>
{};

class CcmathFDimLongDoubleTests : public TestWithParam<FDimTestParams<long double>>
{};

INSTANTIATE_TEST_SUITE_P(FDimDoubleTests, CcmathFDimDoubleTests, ValuesIn(kFDimDoubleTestParams));
INSTANTIATE_TEST_SUITE_P(FDimFloatTests, CcmathFDimFloatTests, ValuesIn(kFDimFloatTestParams));
INSTANTIATE_TEST_SUITE_P(FDimLongDoubleTests, CcmathFDimLongDoubleTests, ValuesIn(kFDimLongDoubleTestParams));

TEST_P(CcmathFDimDoubleTests, FDimWithDoubleReturnsApropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::fdim(param.x, param.y)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST_P(CcmathFDimFloatTests, FDimWithFloatReturnsAppropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::fdim(param.x, param.y)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST_P(CcmathFDimLongDoubleTests, FDimWithLongDoubleReturnsAppropriateValue)
{
	// Arrange
	const auto & param{GetParam()};

	// Act
	const auto actual{ccm::fdim(param.x, param.y)};

	ccm::test::ExpectSameAsStd(actual, param.expected);
}

TEST(CcmathBasicTests, FdimCanBeEvaluatedAtCompileTime)
{
	// Act
	constexpr auto fdim{ccm::fdim(1.0, 1.0)};

	// Assert
	static_assert(fdim == 0.0, "fdim has failed testing that it is static_assert-able!");
	static_assert(std::is_same_v<decltype(ccm::fdim(1.0F, 1)), double>);
	static_assert(std::is_same_v<decltype(ccm::fdim(1, 1.0L)), long double>);
	static_assert(ccm::fdim(16777217, 16777216.0F) == 1.0);
	static_assert(ccm::fdim(2U, -1L) == 3.0);
}
