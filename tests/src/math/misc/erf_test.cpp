// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <gtest/gtest.h>

#include <ccmath/math/misc/erf.hpp>
#include <ccmath/math/misc/erfc.hpp>

#include <cmath>
#include <limits>
#include <type_traits>

static_assert(std::is_same_v<decltype(ccm::erf(0)), double>);
static_assert(std::is_same_v<decltype(ccm::erfc(1U)), double>);
static_assert(ccm::erf(0) == 0 && ccm::erfc(0) == 1);
static_assert(ccm::erff(-1) == -ccm::erff(1));
static_assert(ccm::erfcf(0.5f) == 0.47950012f);
static_assert(ccm::erf(1) > .84270079 && ccm::erf(1) < .84270080);
static_assert(ccm::erfc(2) > .00467773 && ccm::erfc(2) < .00467774);
static_assert(ccm::erfl(0.25L) > 0.27632L && ccm::erfl(0.25L) < 0.27633L);
static_assert(ccm::erfcl(4) > 1.5417e-8L && ccm::erfcl(4) < 1.5418e-8L);

namespace
{
	template <class T>
	void limits_and_signs()
	{
		using L		= std::numeric_limits<T>;
		const T inf = L::infinity();
		EXPECT_EQ(ccm::erf(inf), T(1));
		EXPECT_EQ(ccm::erf(-inf), T(-1));
		EXPECT_EQ(ccm::erfc(inf), T(0));
		EXPECT_FALSE(std::signbit(ccm::erfc(inf)));
		EXPECT_EQ(ccm::erfc(-inf), T(2));
		EXPECT_TRUE(std::isnan(ccm::erf(L::quiet_NaN())));
		EXPECT_TRUE(std::isnan(ccm::erfc(L::quiet_NaN())));
		EXPECT_TRUE(std::isnan(ccm::erf(L::signaling_NaN())));
		EXPECT_TRUE(std::isnan(ccm::erfc(L::signaling_NaN())));
		EXPECT_TRUE(std::signbit(ccm::erf(-T(0))));
		EXPECT_FALSE(std::signbit(ccm::erf(T(0))));
		EXPECT_EQ(ccm::erfc(-T(0)), T(1));
		EXPECT_EQ(ccm::erfc(T(0)), T(1));
		EXPECT_EQ(ccm::erf(L::denorm_min()), L::denorm_min());
		EXPECT_EQ(ccm::erf(-L::denorm_min()), -L::denorm_min());
		EXPECT_EQ(ccm::erf(L::max()), T(1));
		EXPECT_EQ(ccm::erfc(L::max()), T(0));

		// Recover an accurate tail after the direct integral has rounded to one.
		const T x = L::digits == 24 ? T(5) : T(10);
		EXPECT_EQ(ccm::erf(x), T(1));
		EXPECT_GT(ccm::erfc(x), T(0));
		EXPECT_EQ(ccm::erfc(-x), T(2));
	}

	template <class T>
	void monotone_grid()
	{
		const T eps = std::numeric_limits<T>::epsilon();
		T a = -1, b = 2;

		for (int j = -3072; j <= 3072; ++j)
		{
			const T x = T(j) / 256;
			const T f = ccm::erf(x), g = ccm::erfc(x);
			EXPECT_GE(f, a);
			EXPECT_LE(g, b);
			EXPECT_EQ(f, -ccm::erf(-x));
			EXPECT_LE(std::abs((f + g) - 1), 2 * eps);
			a = f;
			b = g;
		}
	}
} // namespace

TEST(CcmathMiscTests, ErrorFunctionLimits)
{
	limits_and_signs<float>();
	limits_and_signs<double>();
	limits_and_signs<long double>();
}

TEST(CcmathMiscTests, ErrorFunctionTinyInputs)
{
	const volatile float single = 0x1.8p-27F;
	EXPECT_EQ(ccm::erf(single), 0x1.b14c3p-27F);

	const volatile double wide = 0x1p-56;
	EXPECT_EQ(ccm::erf(wide), 0x1.20dd750429b6dp-56);
}

TEST(CcmathMiscTests, ErrorFunctionSymmetry)
{
	monotone_grid<float>();
	monotone_grid<double>();
	monotone_grid<long double>();
}
