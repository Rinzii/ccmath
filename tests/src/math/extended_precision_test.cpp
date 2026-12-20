#include "ccmath/__internal/config/type_support.hpp"
#include "ccmath/ccmath.hpp"
#include "ccmath/math/fmanip/__frexp/kernel.hpp"
#include "ccmath/math/fmanip/__scalbn/kernel.hpp"
#include "ccmath/math/power/__hypot/kernel.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "ccmath/math/trig/__cos/kernel.hpp"
#include "ccmath/math/trig/__sin/kernel.hpp"
#include "ccmath/math/trig/__tan/kernel.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
namespace
{
	using Limits = std::numeric_limits<long double>;
	using ccm::test::runtime_value;
	namespace gen = ccm::_internal::gen;

	TEST(ExtendedPrecision, LogarithmsAndPowersPreserveBinades)
	{
		constexpr int bottom = Limits::min_exponent - Limits::digits;
		static_assert(gen::log2_gen(Limits::denorm_min()) == bottom);
		static_assert(gen::exp2_gen(static_cast<long double>(bottom)) == Limits::denorm_min());
		static_assert(gen::pow_gen(2.0L, static_cast<long double>(bottom)) == Limits::denorm_min());
		static_assert(ccm::powl(2.0L, 1200.0L) == 0x1p1200L);
		static_assert(ccm::powl(-1.0L, 0x1p60L + 1.0L) == -1.0L);
		static_assert(ccm::log1pl(0x1p-1200L) == 0x1p-1200L);
		static_assert(ccm::expm1l(-0x1p-1200L) == -0x1p-1200L);

		const auto large = runtime_value(0x1p1200L);
		EXPECT_EQ(ccm::log2l(large), 1200.0L);
		EXPECT_EQ(ccm::exp2l(runtime_value(1200.0L)), large);
		EXPECT_EQ(ccm::powl(large, runtime_value(-1.0L)), 0x1p-1200L);
		EXPECT_GT(ccm::logl(large), 831.0L);
		EXPECT_GT(ccm::log10l(large), 361.0L);
		EXPECT_TRUE(std::isfinite(ccm::expl(runtime_value(11000.0L))));
		EXPECT_TRUE(std::isfinite(ccm::expm1l(runtime_value(11000.0L))));
		EXPECT_GT(ccm::log1pl(runtime_value(Limits::epsilon())), 0.0L);
	}

	TEST(ExtendedPrecision, FullRangeReduction)
	{
		constexpr long double large	  = 0x1p16000L;
		constexpr long double sine	  = 0xb.301c733f168e24db63555fbacc6p-4L;
		constexpr long double cosine  = 0xb.7027515188f5e063356388a17e6p-4L;
		constexpr long double tangent = 0xf.a66a4e6f8b8a7231907f3fb9b62p-4L;
		static_assert(gen::sin_gen(large) == sine);
		static_assert(gen::cos_gen(-large) == cosine);
		static_assert(gen::tan_gen(-large) == -tangent);

		EXPECT_EQ(gen::sin_gen(runtime_value(-large)), -sine);
		EXPECT_EQ(gen::cos_gen(runtime_value(large)), cosine);
		EXPECT_EQ(gen::tan_gen(runtime_value(large)), tangent);
		EXPECT_TRUE(std::isfinite(gen::cos_gen(runtime_value(Limits::max()))));
		EXPECT_TRUE(std::signbit(gen::sin_gen(runtime_value(-0.0L))));
		EXPECT_TRUE(std::signbit(gen::tan_gen(runtime_value(-0.0L))));
		EXPECT_TRUE(std::isnan(gen::tan_gen(runtime_value(Limits::infinity()))));
	}

	TEST(ExtendedPrecision, InverseTrigNearEndpoints)
	{
		constexpr long double inside = 1.0L - Limits::epsilon();
		static_assert(ccm::acosl(inside) > 0.0L);
		static_assert(ccm::atan2l(Limits::max(), Limits::min()) > 1.57L);
		EXPECT_GT(ccm::acosl(runtime_value(inside)), 0.0L);
		EXPECT_LT(ccm::asinl(runtime_value(inside)), ccm::asinl(1.0L));
		EXPECT_EQ(ccm::atanl(runtime_value(-0x1p-1200L)), -0x1p-1200L);
		EXPECT_LT(ccm::atan2l(runtime_value(-0.0L), runtime_value(-1.0L)), -3.14L);
	}

	TEST(ExtendedPrecision, ScalingRootsAndDistances)
	{
		constexpr long double scale = 0x1p1200L;
		static_assert(ccm::cbrtl(-scale) == -0x1p400L);
		static_assert(ccm::hypotl(3.0L * scale, 4.0L * scale) == 5.0L * scale);
		static_assert(ccm::hypot(2.0L * scale, 3.0L * scale, 6.0L * scale) == 7.0L * scale);

		int exponent{};
		const long double fraction = gen::frexp_gen(runtime_value(-scale), exponent);
		EXPECT_EQ(fraction, -0.5L);
		EXPECT_EQ(exponent, 1201);
		EXPECT_EQ(gen::scalbn_gen(fraction, exponent), -scale);
		EXPECT_EQ(gen::scalbn_gen(runtime_value(scale), -2400), 0x1p-1200L);
		EXPECT_EQ(gen::hypot_gen(runtime_value(3.0L * scale), runtime_value(4.0L * scale)), 5.0L * scale);
		EXPECT_EQ(gen::hypot_gen(runtime_value(Limits::denorm_min() * 3), runtime_value(Limits::denorm_min() * 4)), Limits::denorm_min() * 5);
	}

	TEST(ExtendedPrecision, GammaNearPolesAndOutsideDoubleRange)
	{
		static_assert(ccm::lgammal(1.0L + Limits::epsilon()) < 0.0L);
		static_assert(ccm::lgammal(1.0L - Limits::epsilon()) > 0.0L);
		EXPECT_GT(ccm::tgammal(runtime_value(180.0L)), std::numeric_limits<double>::max());
		EXPECT_LT(ccm::tgammal(runtime_value(-176.5L)), 0.0L);
		EXPECT_GT(ccm::tgammal(runtime_value(-2.0L + Limits::epsilon())), 0.0L);
		EXPECT_TRUE(std::isfinite(ccm::lgammal(runtime_value(0x1p1200L))));
	}
} // namespace
#endif
