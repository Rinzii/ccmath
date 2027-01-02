#include "utils/fenv_fixture.hpp"

#include <gtest/gtest.h>

#include <ccmath/__internal/predef/inline_asm.hpp> // IWYU pragma: keep
#include <ccmath/__internal/support/fenv/fenv_support.hpp>
#include <ccmath/__internal/support/fenv/rounding_mode.hpp>
#include <ccmath/__internal/support/fp/directional_rounding_utils.hpp>
#include <ccmath/__internal/support/fp/nearest_integer.hpp>
#include <ccmath/__internal/support/fp/range_result.hpp>
#include <ccmath/__internal/types/sign.hpp>

#include <cerrno>
#include <cfenv>
#include <cstdlib>

#if defined(CCM_CONFIG_DISABLE_INLINE_ASM) || defined(_MSC_VER)
	#if defined(CCM_INLINE_ASM) || defined(CCM_ASM_FP_REGISTER)
		#error "Inline assembly must be disabled."
	#endif
#endif

namespace fenv = ccm::_internal::support::fenv;

static_assert(fenv::get_rounding_mode() == fenv::constant_eval_rounding_mode());
static_assert(fenv::rounding_mode_is_round_up() == (fenv::configured_rounding_mode == CCM_FE_UPWARD));
static_assert(fenv::rounding_mode_is_round_to_nearest() == (fenv::configured_rounding_mode == CCM_FE_TONEAREST));

TEST(CcmathRoundingMode, UnavailableMode)
{
	using fenv::checked_rounding_mode;

	for (const int mode : {CCM_FE_TONEAREST, CCM_FE_DOWNWARD, CCM_FE_UPWARD, CCM_FE_TOWARDZERO})
	{
		EXPECT_EQ(checked_rounding_mode(mode), mode);
	}

#ifndef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
	EXPECT_EQ(checked_rounding_mode(-1), -1);
#elif defined(GTEST_HAS_DEATH_TEST) && GTEST_HAS_DEATH_TEST
	#ifdef CCM_CONFIG_FREESTANDING
	constexpr auto diagnostic = "";
	#else
	constexpr auto diagnostic = "get_rounding_mode -1";
	#endif
	EXPECT_EXIT(static_cast<void>(checked_rounding_mode(-1)), ::testing::ExitedWithCode(EXIT_FAILURE), diagnostic);
#endif
}

TEST(CcmathRoundingMode, ObservesChangesWithoutAlteringFlags)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO, FE_TONEAREST})
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode scope(mode);
		if (!scope.active())
		{
			GTEST_SKIP() << "Rounding mode unavailable";
		}

#if defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY) || !defined(CCM_CONFIG_HAS_FENV)
		constexpr int expected = CCM_FE_TONEAREST;
#else
		const int expected = mode;
#endif

		for (int preset : {0, FE_INVALID})
		{
			ASSERT_TRUE(ccm::test::ClearFenvExceptions());
			if (preset != 0)
			{
				ASSERT_EQ(std::feraiseexcept(preset), 0);
			}

			const int flags		  = ccm::test::CurrentFenvExceptions();
			volatile int observed = fenv::get_rounding_mode();
			EXPECT_EQ(static_cast<int>(observed), expected);
			EXPECT_EQ(fenv::rounding_mode_is_round_to_nearest(), expected == CCM_FE_TONEAREST);
			EXPECT_EQ(fenv::rounding_mode_is_round_up(), expected == CCM_FE_UPWARD);
			EXPECT_EQ(fenv::rounding_mode_is_round_down(), expected == CCM_FE_DOWNWARD);
			EXPECT_EQ(fenv::rounding_mode_is_round_to_zero(), expected == CCM_FE_TOWARDZERO);
			EXPECT_EQ(ccm::test::CurrentFenvExceptions(), flags);
			EXPECT_EQ(std::fegetround(), mode);
		}
	}
}

TEST(CcmathRoundingMode, NearestIntegerAroundHalf)
{
	using ccm::_internal::support::fp::nearest_integer;
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	ccm::test::ForEachRoundingMode(
		[](int)
		{
			volatile float below_f = 0x1.fffffep-2F;
			volatile float above_f = 0x1.000002p-1F;
			EXPECT_EQ(nearest_integer(below_f), 0.0F);
			EXPECT_EQ(nearest_integer(-below_f), 0.0F);
			EXPECT_EQ(nearest_integer(above_f), 1.0F);
			EXPECT_EQ(nearest_integer(-above_f), -1.0F);

			volatile double below = 0x1.fffffffffffffp-2;
			volatile double above = 0x1.0000000000001p-1;
			EXPECT_EQ(nearest_integer(below), 0.0);
			EXPECT_EQ(nearest_integer(-below), 0.0);
			EXPECT_EQ(nearest_integer(above), 1.0);
			EXPECT_EQ(nearest_integer(-above), -1.0);
		});
}

TEST(CcmathRoundingMode, SmallCorrectionsFollowActiveMode)
{
	using namespace ccm::_internal::support::fp;
	using ccm::_internal::types::Sign;
	static_assert(round_result_slightly_down(1.0) == 1.0);
	static_assert(round_result_slightly_up(1.0) == 1.0);

	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());

	for (int mode : ccm::test::kCcmathRoundingModes)
	{
		SCOPED_TRACE(ccm::test::RoundingModeName(mode));
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());
		EXPECT_EQ(round_result_slightly_down(1.0), mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? 0x1.fffffffffffffp-1 : 1.0);
		EXPECT_EQ(round_result_slightly_up(1.0), mode == FE_UPWARD ? 0x1.0000000000001p0 : 1.0);
		EXPECT_EQ(round_with_small_correction(1.0, Sign::NEG), mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? 0x1.fffffffffffffp-1 : 1.0);
		EXPECT_EQ(round_with_small_correction(-1.0, Sign::POS), mode == FE_UPWARD || mode == FE_TOWARDZERO ? -0x1.fffffffffffffp-1 : -1.0);
		EXPECT_EQ(round_with_small_correction(1.0, Sign::POS), mode == FE_UPWARD ? 0x1.0000000000001p0 : 1.0);
		EXPECT_EQ(round_with_small_correction(-1.0, Sign::NEG), mode == FE_DOWNWARD ? -0x1.0000000000001p0 : -1.0);
	}
}

TEST(CcmathRoundingMode, ErrorReportingIsIndependentOfRounding)
{
	const ccm::test::ScopedFenvEnvironment environment;
	ASSERT_TRUE(environment.active());
	ASSERT_TRUE(ccm::test::ClearFenvExceptions());

	const int saved = errno;
	errno			= 0;
	fenv::set_errno_if_required(EDOM);
	const int observed = errno;
	errno			   = saved;

	constexpr int handling			  = fenv::ccm_math_err_handling();
	constexpr bool reports_errno	  = (handling & fenv::get_mode(fenv::ccm_math_err_mode::eErrno)) != 0;
	constexpr bool reports_exceptions = (handling & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0;
	EXPECT_EQ(observed, reports_errno ? EDOM : 0);
	EXPECT_EQ(fenv::raise_except_if_required(CCM_FE_INVALID), 0);
	EXPECT_EQ(ccm::test::CurrentFenvExceptions() & FE_INVALID, reports_exceptions ? FE_INVALID : 0);

#if (CCM_MATH) == CCM_MATH_FAST
	static_assert(!reports_errno && !reports_exceptions);
	static_assert(!fenv::is_errno_enabled());
#endif
}
