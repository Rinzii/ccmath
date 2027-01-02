#include "ccmath/ccmath.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <limits>
#include <type_traits>

namespace
{
	template <typename T>
	void check_pair(T x, T y, T expected, int range_flag = 0)
	{
		using namespace ccm::_internal::support::fenv;
		constexpr bool reports_errno	  = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0;
		constexpr bool reports_exceptions = (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;

		const ccm::test::ScopedFenvEnvironment environment;
		ASSERT_TRUE(environment.active());
		const int mode = std::fegetround();

		for (const bool swap : {false, true})
		{
			const T first  = ccm::test::runtime_value(swap ? y : x);
			const T second = ccm::test::runtime_value(swap ? x : y);
			SCOPED_TRACE(::testing::Message() << first << ", " << second);

			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			const int saved_errno = errno;
			errno				  = EILSEQ;
			const T rounded		  = ccm::logaddexp(first, second);
			const int observed	  = errno;
			errno				  = saved_errno;
			const int flags		  = std::fetestexcept(FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW);

			EXPECT_EQ(std::fegetround(), mode);
			ccm::test::ExpectFpEq(rounded, expected);
			if (std::isnan(expected))
			{
				EXPECT_TRUE(ccm::_internal::support::fp::FPBits<T>{rounded}.is_quiet_nan());
			}

			EXPECT_EQ(observed, range_flag != 0 && reports_errno ? ERANGE : EILSEQ);
			if constexpr (reports_exceptions)
			{
				EXPECT_EQ(flags, range_flag);
			}
		}
	}

	template <typename T>
	void check_special_values()
	{
		constexpr T inf = std::numeric_limits<T>::infinity();
		constexpr T nan = std::numeric_limits<T>::quiet_NaN();
		check_pair(nan, nan, nan);

		for (const T x : {-inf, T{-3}, -T{0}, T{0}, T{3}, inf})
		{
			check_pair(x, nan, nan);
			check_pair(x, inf, inf);
			check_pair(x, -inf, x);
		}
	}
} // namespace

TEST(CcmathExponentialTests, LogaddexpOverloads)
{
	static_assert(std::is_same_v<decltype(ccm::logaddexp(1.0F, 2.0F)), float>);
	static_assert(std::is_same_v<decltype(ccm::logaddexp(1.0F, 2)), double>);
	static_assert(std::is_same_v<decltype(ccm::logaddexp(1, 2)), double>);
	static_assert(std::is_same_v<decltype(ccm::logaddexp(1.0L, 2.0)), long double>);
	static_assert(noexcept(ccm::logaddexp(1.0, 2.0)));
	static_assert(noexcept(ccm::logaddexp(1.0F, 2)));

	constexpr double inf = std::numeric_limits<double>::infinity();
	static_assert(ccm::logaddexp(-inf, -inf) == -inf);
	static_assert(ccm::signbit(ccm::logaddexp(-inf, -0.0)));
	static_assert(ccm::isnan(ccm::logaddexp(inf, std::numeric_limits<double>::quiet_NaN())));
	static_assert(ccm::logaddexp(1000, 1000) == 0x1.f458b90bfbe8ep9);
	static_assert(ccm::logaddexp(-1000.0F, -1000.0F) == -0x1.f3a746p9F);
	static_assert(ccm::logaddexp(0.0F, -40) == 0x1.39792499b1a24p-58);
	static_assert(ccm::logaddexp(1.0L, -1000.0) == 1.0L);
	static_assert(ccm::logaddexp(-0x1.62e42fefa39efp-1, -0x1.62e42fefa39efp-1) == 0x1.abc9e3b39803fp-56); // Residual after canceling ln(2).
}

TEST(CcmathExponentialTests, LogaddexpSpecialValues)
{
	check_special_values<float>();
	check_special_values<double>();
	check_special_values<long double>();
}

TEST(CcmathExponentialTests, LogaddexpCancellation)
{
	check_pair(-0x1.62e43p-1F, -0x1.62e43p-1F, -0x1.05c61p-29F);					 // Float rounds -ln(2) down.
	check_pair(-0x1.62e42fefa39efp-1, -0x1.62e42fefa39efp-1, 0x1.abc9e3b39803fp-56); // Double rounds -ln(2) up.
	check_pair(-0.5, -0.625, 0x1.0f90154158dcfp-3);									 // Gap of exactly 1/8.
	check_pair(-0x1.fffffffffffffp-2, -0.625, 0x1.0f90154158ddp-3);					 // Next double above -1/2.
}

TEST(CcmathExponentialTests, LogaddexpMidpoints)
{
	static_assert(ccm::logaddexp(-0x1.000bcp-10F, -0x1.9e38a6p-40F) == 0x1.62a432p-1F);
	check_pair(-0x1.000bcp-10F, -0x1.9e38a6p-40F, 0x1.62a432p-1F);					   // Just above the lower midpoint.
	check_pair(-0x1.0003cp-10F, 0x1.f2dd7ep-35F, 0x1.62a432p-1F);					   // Just below the upper midpoint.
	check_pair(-0x1.87790052016a6p-42, -0x1.07655b93db718p+6, -0x1.87790052016a5p-42); // Just above the lower midpoint.
}

TEST(CcmathExponentialTests, LogaddexpRangeAndRounding)
{
	constexpr double maximum = std::numeric_limits<double>::max();
	constexpr double large	 = maximum * 0.75;
	constexpr double tiny	 = std::numeric_limits<double>::denorm_min();

	for (const int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		const bool up			   = mode == FE_UPWARD;
		const bool toward_positive = up || mode == FE_TOWARDZERO;
		check_pair(large, -large, up ? std::nextafter(large, maximum) : large);
		check_pair(-0x1.fffffffffffffp53, -0x1p54, toward_positive ? -0x1.ffffffffffffep53 : -0x1.fffffffffffffp53); // Adjacent doubles at -2^54.
		check_pair(maximum, maximum, up ? std::numeric_limits<double>::infinity() : maximum, up ? FE_OVERFLOW : 0);
		check_pair(0.0, -1000.0, up ? tiny : 0.0, FE_UNDERFLOW); // Below half the least subnormal.
		check_pair(-0.0, -maximum, up ? tiny : 0.0, FE_UNDERFLOW);
		check_pair(-tiny, -1000.0, toward_positive ? -0.0 : -tiny, FE_UNDERFLOW);			   // Rounds to -0 toward zero.
		check_pair(0.0, -720.0, up ? 0x1.32769b92cp-1039 : 0x1.32769b92ap-1039, FE_UNDERFLOW); // Nonzero subnormal tail.
		check_pair(1.0, -1000.0, up ? 0x1.0000000000001p0 : 1.0);							   // Only upward advances 1.
		check_pair(1.0, -maximum, up ? 0x1.0000000000001p0 : 1.0);
		check_pair(1.0F, -std::numeric_limits<float>::max(), up ? 0x1.000002p0F : 1.0F);
		check_pair(1.0L, -std::numeric_limits<long double>::max(), up ? std::nextafter(1.0L, 2.0L) : 1.0L);
		check_pair(-1.0, -1000.0, toward_positive ? -0x1.fffffffffffffp-1 : -1.0);							// Toward zero also advances -1.
		check_pair(0.0, -40.0, up ? 0x1.39792499b1a25p-58 : 0x1.39792499b1a24p-58);							// Tail below half an ULP at 1.
		check_pair(0.0, -600.0, up ? 0x1.4dd4d0d12c072p-866 : 0x1.4dd4d0d12c071p-866);						// Normal tail, square underflows.
		check_pair(tiny, -0.001, up || mode == FE_TONEAREST ? 0x1.62a2aaea15bd9p-1 : 0x1.62a2aaea15bd8p-1); // Subnormal input, normal result.
		check_pair(-1.0, -2.0, toward_positive ? -0x1.5f9c2a0209f6dp-1 : -0x1.5f9c2a0209f6ep-1);
	}
}
