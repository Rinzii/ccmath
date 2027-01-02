// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "utils/fenv_fixture.hpp"
#include "utils/test_runtime.hpp"
#include "utils/ulp_distance.hpp"

#include <gtest/gtest.h>

#include <ccmath/math/hyper.hpp>

#include <cfenv>
#include <cfloat>
#include <cmath>
#include <limits>
#include <type_traits>

namespace
{
	template <typename T>
	void CheckHyperbolic()
	{
		using ccm::test::runtime_value;
		constexpr T zero = 0;
		constexpr T one	 = 1;
		constexpr T inf	 = std::numeric_limits<T>::infinity();

		static_assert(ccm::acosh(one) == zero);
		static_assert(ccm::asinh(zero) == zero);
		static_assert(ccm::atanh(zero) == zero);
		static_assert(ccm::cosh(zero) == one);
		static_assert(ccm::sinh(zero) == zero);
		static_assert(ccm::tanh(zero) == zero);
		static_assert(ccm::tanh(-inf) == -one);
		static_assert(ccm::cosh(-inf) == inf);
		static_assert(ccm::sinh(-inf) == -inf);
		static_assert(ccm::acosh(inf) == inf);
		static_assert(ccm::asinh(-inf) == -inf);

		EXPECT_EQ(ccm::acosh(runtime_value(one)), zero);
		EXPECT_EQ(ccm::cosh(runtime_value(zero)), one);
		EXPECT_EQ(ccm::sinh(runtime_value(zero)), zero);
		EXPECT_EQ(ccm::tanh(runtime_value(zero)), zero);
		EXPECT_EQ(ccm::asinh(runtime_value(zero)), zero);
		EXPECT_EQ(ccm::atanh(runtime_value(zero)), zero);
		EXPECT_TRUE(std::signbit(ccm::sinh(runtime_value(-zero))));
		EXPECT_TRUE(std::signbit(ccm::tanh(runtime_value(-zero))));
		EXPECT_TRUE(std::signbit(ccm::asinh(runtime_value(-zero))));
		EXPECT_TRUE(std::signbit(ccm::atanh(runtime_value(-zero))));
		EXPECT_EQ(ccm::atanh(runtime_value(-one)), -inf);
		EXPECT_EQ(ccm::atanh(runtime_value(one)), inf);
		EXPECT_TRUE(std::isnan(ccm::acosh(runtime_value(-one))));
		EXPECT_TRUE(std::isnan(ccm::atanh(runtime_value(inf))));
		EXPECT_EQ(ccm::cosh(runtime_value(-inf)), inf);
		EXPECT_EQ(ccm::tanh(runtime_value(inf)), one);
		EXPECT_TRUE(std::isfinite(ccm::acosh(runtime_value(std::numeric_limits<T>::max()))));
		EXPECT_TRUE(std::isfinite(ccm::asinh(runtime_value(std::numeric_limits<T>::max()))));
	}

	template <typename T>
	void CheckHyperbolicValues()
	{
		for (const T x : {T(0x1p-30), T(0.25), T(0.5), T(0.9375), T(1), T(2), T(17), T(80)})
		{
			const auto arg = ccm::test::runtime_value(x);
			EXPECT_DOUBLE_EQ(ccm::sinh(-arg), std::sinh(-arg));
			EXPECT_DOUBLE_EQ(ccm::cosh(arg), std::cosh(arg));
			EXPECT_DOUBLE_EQ(ccm::tanh(-arg), std::tanh(-arg));
			EXPECT_DOUBLE_EQ(ccm::asinh(arg), std::asinh(arg));
			if (arg >= T(1))
			{
				EXPECT_DOUBLE_EQ(ccm::acosh(arg), std::acosh(arg));
			}
			else
			{
				EXPECT_DOUBLE_EQ(ccm::atanh(-arg), std::atanh(-arg));
			}
		}
	}
} // namespace

TEST(CcmathHyperbolic, SpecialValues)
{
	CheckHyperbolic<float>();
	CheckHyperbolic<double>();
	CheckHyperbolic<long double>();
}

TEST(CcmathHyperbolic, SinhNearOverflow)
{
	const auto check = [](auto x, auto expected)
	{
		const auto actual = ccm::sinh(ccm::test::runtime_value(x));
		EXPECT_LE(ccm::test::ulp::distance_or_max(actual, expected), 4U);
	};

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		// Squaring exp(|x|/2) missed these MPFR values by five ULP.
		const bool downward = mode == FE_DOWNWARD;
		check(-0x1.633a1c39d7986p+9, downward ? -0x1.f4ec19dcc72c1p+1023 : -0x1.f4ec19dcc72c0p+1023);

#if LDBL_MANT_DIG == 64
		// Binary80 failed on distinct inputs for downward and upward rounding.
		check(-0xb.16f4825cd70a81ap+10L, downward ? -0xf.d80ba4940a9898ap+16378L : -0xf.d80ba4940a98989p+16378L);

		const bool inward = mode == FE_UPWARD || mode == FE_TOWARDZERO;
		check(-0xb.169587b2a99fb54p+10L, inward ? -0xe.5e4f6d1a1ac85c9p+16376L : -0xe.5e4f6d1a1ac85cap+16376L);
#elif LDBL_MANT_DIG == 113
		// Binary128 failed just below overflow under upward rounding.
		check(-0x1.62e9bb80635d81d36125b64da4a2p+13L, downward ? -0xf.fffffffffffffffffffffff7e618p+16380L : -0xf.fffffffffffffffffffffff7e61p+16380L);
#endif
	}
}

TEST(CcmathHyperbolic, TanhSmallArguments)
{
	const auto check = [](double x, double expected)
	{
		const auto actual = ccm::tanh(ccm::test::runtime_value(x));
		EXPECT_LE(ccm::test::ulp::distance_or_max(actual, expected), 4U);

#if LDBL_MANT_DIG == 53
		const auto extended = ccm::tanhl(ccm::test::runtime_value(static_cast<long double>(x)));
		EXPECT_LE(ccm::test::ulp::distance_or_max(extended, static_cast<long double>(expected)), 4U);
#endif
	};

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		// Under directed rounding the expm1 quotient missed MPFR by up to 6, 6 and 5 ULP, respectively.
		const bool inward = mode == FE_UPWARD || mode == FE_TOWARDZERO;
		check(-0x1.f52c8ea59c21p-5, inward ? -0x1.f48cba7da9e53p-5 : -0x1.f48cba7da9e54p-5);
		check(-0x1.f82d5937f5e2p-4, mode == FE_DOWNWARD ? -0x1.f5a56c8e8cea5p-4 : -0x1.f5a56c8e8cea4p-4);
		check(0x1.f82d5937f5e2p-4, mode == FE_UPWARD ? 0x1.f5a56c8e8cea5p-4 : 0x1.f5a56c8e8cea4p-4);
	}
}

TEST(CcmathHyperbolic, FiniteValues)
{
	static_assert(std::is_same_v<decltype(ccm::sinh(1)), double>);
	static_assert(std::is_same_v<decltype(ccm::atanhf(0)), float>);
	static_assert(std::is_same_v<decltype(ccm::acoshl(1)), long double>);
	static_assert(ccm::sinh(0.5) > 0.52 && ccm::sinh(0.5) < 0.53);
	static_assert(ccm::acosh(2.0) > 1.31 && ccm::acosh(2.0) < 1.32);
	CheckHyperbolicValues<double>();
	EXPECT_FLOAT_EQ(ccm::tanhf(0.5F), std::tanh(0.5F));
	EXPECT_FLOAT_EQ(ccm::asinhf(0.25F), std::asinh(0.25F));
	EXPECT_FLOAT_EQ(ccm::atanhf(0.75F), std::atanh(0.75F));
	EXPECT_FLOAT_EQ(ccm::acoshf(3.0F), std::acosh(3.0F));
	EXPECT_FLOAT_EQ(ccm::sinhf(89.0F), std::sinh(89.0F));
	EXPECT_FLOAT_EQ(ccm::coshf(89.0F), std::cosh(89.0F));
}
