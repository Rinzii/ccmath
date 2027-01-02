#include "gamma.hpp"
#include "mpfr_oracle_harness.hpp"
#include "softfloat_reference.hpp"

#include <gtest/gtest.h>

#include <ccmath/math/misc/lerp.hpp>

#include <cfenv>
#include <cmath>
#include <limits>

namespace
{
	using namespace ccm::test::oracle;

	TEST(OracleConversion, OverflowAndUnderflowUseRequestedRounding)
	{
		using L = std::numeric_limits<long double>;
		mpfr_scratch<1> ref;
		ref.ensure(2 * L::digits);

		for (int ambient : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			ScopedMpfrRoundingMode restore(ambient);
			ASSERT_TRUE(restore);

			for (int sign : {-1, 1})
			{
				const auto outward = sign > 0 ? MPFR_RNDU : MPFR_RNDD;
				const auto inward  = sign > 0 ? MPFR_RNDD : MPFR_RNDU;
				mpfr_set_si_2exp(ref.out, sign, L::max_exponent + 2, MPFR_RNDN);
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, inward), sign * L::max());
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, MPFR_RNDZ), sign * L::max());
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, outward), sign * L::infinity());
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, MPFR_RNDN), sign * L::infinity());

				// Half of the smallest subnormal is a tie with signed zero.
				mpfr_set_si_2exp(ref.out, sign, L::min_exponent - L::digits - 1, MPFR_RNDN);
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, outward), sign * L::denorm_min());

				for (auto mode : {inward, MPFR_RNDZ, MPFR_RNDN})
				{
					const long double value = mpfr_get_bounded_ld(ref.out, mode);
					EXPECT_EQ(value, 0.0L);
					EXPECT_EQ(std::signbit(value), sign < 0);
				}

				mpfr_mul_ui(ref.out, ref.out, 3, MPFR_RNDN);
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, MPFR_RNDN), sign * (2 * L::denorm_min()));
				EXPECT_EQ(mpfr_get_bounded_ld(ref.out, inward), sign * L::denorm_min());
			}

			EXPECT_EQ(std::fegetround(), ambient);
		}
	}

	TEST(OracleMajority, EachParticipantCanDisagree)
	{
		EXPECT_EQ(majority(1.0, 1.0, 1.0).agreement, Agreement::unanimous);
		EXPECT_EQ(majority(2.0, 1.0, 1.0).agreement, Agreement::references);
		EXPECT_EQ(majority(1.0, 2.0, 1.0).agreement, Agreement::with_independent);
		EXPECT_EQ(majority(1.0, 1.0, 2.0).agreement, Agreement::with_mpfr);
		EXPECT_FALSE(majority(1.0, 2.0, 3.0).expected);
	}

	TEST(OracleMajority, SignedZeroAndNan)
	{
		const auto zero = majority(-0.0, 0.0, -0.0);
		ASSERT_TRUE(zero.expected);
		EXPECT_TRUE(std::signbit(*zero.expected));

		const double nan	   = std::numeric_limits<double>::quiet_NaN();
		const auto exceptional = majority(1.0, nan, -nan);
		ASSERT_TRUE(exceptional.expected);
		EXPECT_TRUE(std::isnan(*exceptional.expected));
	}

	TEST(OracleMajority, NoMajorityFailsEvenWithAnUlpAllowance)
	{
		run_summary<double> summary;
		const auto failure = evaluate_binary_mpfr_case<double>(
			{2.0, 2.0, "split vote"},
			"pow",
			"public_default",
			ccm::test::pow_path::validation_path::public_default,
			[](double, double)
			{
				return 4.0;
			},
			[](double, double, mpfr_prec_t, mpfr_rnd_t)
			{
				return 0x1.0000000000001p+2;
			},
			[](double, double)
			{
				return Reference<double>{0x1.fffffffffffffp+1, "CORE-MATH"};
			},
			[](auto, double, double)
			{
				return false;
			},
			256,
			4,
			summary);

		ASSERT_TRUE(failure);
		EXPECT_EQ(failure->event_kind, "no_majority");
		EXPECT_TRUE(is_hard_oracle_failure(*failure));
		EXPECT_EQ(summary.failure_count, 1U);
		EXPECT_EQ(summary.max_observed_ulp, 0U);
	}

	TEST(OracleReferences, IndependentRoundingIsScoped)
	{
		const int original = std::fegetround();
		const auto lower   = independent_reference("pow", 2.0, 0.5, 0.0, FE_DOWNWARD);
		const auto upper   = independent_reference("pow", 2.0, 0.5, 0.0, FE_UPWARD);
		EXPECT_EQ(std::fegetround(), original);
		EXPECT_EQ(lower.source, "CORE-MATH");
		EXPECT_EQ(lower.value, 0x1.6a09e667f3bccp+0);
		EXPECT_EQ(upper.value, 0x1.6a09e667f3bcdp+0);
	}

	TEST(OracleReferences, DirectedRoundingForTranscendentals)
	{
		// These inputs produced three distinct votes with the Windows CRT.
		const auto upper = independent_reference("exp", -0x1p-26, 0.0, 0.0, FE_UPWARD);
		const auto lower = independent_reference("log10", 10.0, 0.0, 0.0, FE_DOWNWARD);
		EXPECT_EQ(upper.source, "CORE-MATH");
		EXPECT_EQ(upper.value, 0x1.ffffff8000001p-1);
		EXPECT_EQ(lower.value, 1.0);
	}

	TEST(OracleReferences, CoreMathConstantsRespectDirectedRounding)
	{
		constexpr double inf = std::numeric_limits<double>::infinity();

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			const auto result = independent_reference("pow", -inf, 0.5, 0.0, mode);
			EXPECT_EQ(result.source, "CORE-MATH");
			EXPECT_EQ(result.value, inf);
		}

		// Positive results below the smallest subnormal round up to it.
		EXPECT_EQ(independent_reference("pow", 0x1p-20F, 0x1p20F, 0.0F, FE_UPWARD).value, std::numeric_limits<float>::denorm_min());
		EXPECT_EQ(independent_reference("exp2", -1075.0, 0.0, 0.0, FE_UPWARD).value, std::numeric_limits<double>::denorm_min());

		// The corrections are smaller than one ULP near +1 and -1.
		EXPECT_EQ(independent_reference("pow", 0x1.ef0fea1f6285p+643, 0x1.90328f4df7f32p-962, 0.0, FE_UPWARD).value, 0x1.0000000000001p+0);

		for (int mode : {FE_UPWARD, FE_TOWARDZERO})
		{
			EXPECT_EQ(independent_reference("expm1", -0x1.2b737ade2f1bap+5, 0.0, 0.0, mode).value, -0x1.fffffffffffffp-1);
		}
	}

	TEST(OracleReferences, SoftFloatArithmetic)
	{
		EXPECT_EQ(independent_reference("sqrt", 4.0).source, "SoftFloat");
		EXPECT_EQ(independent_reference("sqrt", 2.0).value, 0x1.6a09e667f3bcdp+0);
		EXPECT_EQ(independent_reference("fma", 1.0 + 0x1p-27, 1.0 - 0x1p-27, -1.0).value, -0x1p-54);
		EXPECT_EQ(independent_reference("remainder", 7.0F, 4.0F).value, -1.0F);
		EXPECT_EQ(independent_reference("fmod", -7.0F, 4.0F).value, -3.0F);
		EXPECT_EQ(independent_reference("add", 1.0, 0x1p-53, 0.0, FE_UPWARD).value, 0x1.0000000000001p+0);
		EXPECT_EQ(independent_reference("add", 1.0, 0x1p-53).value, 1.0);
		EXPECT_TRUE(std::signbit(independent_reference("sub", 1.0, 1.0, 0.0, FE_DOWNWARD).value));
		EXPECT_EQ(independent_reference("mul", 3.0F, 0.25F).value, 0.75F);
		EXPECT_EQ(independent_reference("div", 1.0, 3.0, 0.0, FE_TOWARDZERO).value, 0x1.5555555555555p-2);
		EXPECT_EQ(independent_reference("round", -0.5L).value, -1.0L);
	}

	TEST(OracleReferences, TernaryPrecisionIsIsolated)
	{
		EXPECT_EQ(mpfr_reference("tgamma", 3.0), 2.0);
		const auto precision = thread_scratch<3>().precision;
		EXPECT_EQ(mpfr_reference("lerp", 1.0, -2.0, 1.0 / 3), 0x1p-54);
		EXPECT_EQ(mpfr_reference("fma", 1.0 + 0x1p-27, 1.0 - 0x1p-27, -1.0), -0x1p-54);
		EXPECT_EQ(mpfr_reference("lgamma", 1.0), 0.0);
		EXPECT_EQ(thread_scratch<3>().precision, precision);
	}

	TEST(OracleReferences, Interpolation)
	{
		const auto check = [](auto x, auto y, auto weight, auto expected, int rounding = FE_TONEAREST)
		{
			SCOPED_TRACE(::testing::Message() << "a=" << x << " b=" << y << " t=" << weight << " rounding=" << rounding);
			EXPECT_TRUE(same_value(mpfr_reference("lerp", x, y, weight, rounding), expected));
			EXPECT_TRUE(same_value(independent_reference("lerp", x, y, weight, rounding).value, expected));
		};

		const auto check_zeros = [&check](auto one)
		{
			using T = decltype(one);

			for (const T first : {T{}, -T{}})
			{
				const T last = -first;

				for (const int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
				{
					check(first, last, T{}, first, mode);
					check(first, last, -T{}, first, mode);
					check(first, last, one / 2, last, mode);
					check(first, last, one, last, mode);
				}
			}
		};

		check_zeros(1.0F);
		check_zeros(1.0);
		check_zeros(1.0L);

		check(1.0, -2.0, 1.0 / 3, 0x1p-54);						   // Double rounds 1/3 down.
		check(1.0F, -2.0F, 1.0F / 3, -0x1p-25F);				   // Float rounds 1/3 up.
		check(1.0, 2.0, 0x1p-53, 0x1.0000000000001p+0, FE_UPWARD); // Halfway above 1.
		check(1.0, -1.0, 0.5, -0.0, FE_DOWNWARD);
		check(-std::numeric_limits<double>::denorm_min(), 0.0, 0.5, -0.0);
		const auto maximum = std::numeric_limits<long double>::max();
		check(-maximum, maximum, 0.5L, 0.0L);
		const auto infinity = std::numeric_limits<double>::infinity();
		check(1.0, 1.0, infinity, 1.0);
		check(0.0, 1.0, infinity, infinity);
		check(1.0, 0.0, infinity, -infinity);
		check(0.0, infinity, 0.0, std::numeric_limits<double>::quiet_NaN());
		check(1.0, infinity, 1.0, infinity);
		check(1.0, infinity, 0.5, infinity);
	}

	TEST(OracleReferences, InterpolationOverflowBoundary)
	{
		const auto check = [](auto one)
		{
			using T					 = decltype(one);
			using Limits			 = std::numeric_limits<T>;
			const T high			 = std::scalbn(one, Limits::max_exponent - 1);
			const T below_one		 = one - Limits::epsilon() / 2;
			const T second_below_one = one - Limits::epsilon();
			const T small			 = 2 * one / Limits::epsilon();

			for (const int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
			{
				const ccm::test::ScopedRoundingMode rounding(mode);
				ASSERT_TRUE(rounding.active());

				for (const T sign : {-one, one})
				{
					for (const T last : {T{}, Limits::denorm_min(), -Limits::denorm_min(), small, -small, high, -high})
					{
						for (const T weight : {-below_one, -second_below_one, -one, -2 * one})
						{
							const T first = sign * high;
							SCOPED_TRACE(::testing::Message() << std::hexfloat << "a=" << first << " b=" << last << " t=" << weight << " mode=" << mode);
							const T reference = mpfr_reference("lerp", first, last, weight, mode);
							EXPECT_TRUE(same_value(independent_reference("lerp", first, last, weight, mode).value, reference));
							const T actual = ccm::lerp(first, last, weight);
							EXPECT_TRUE(same_value(actual, reference)) << std::hexfloat << "actual=" << actual << " expected=" << reference;
							const T generic = ccm::_internal::gen::lerp_gen(first, last, weight);
							EXPECT_TRUE(same_value(generic, reference)) << std::hexfloat << "actual=" << generic << " expected=" << reference;
						}
					}
				}
			}
		};

		check(1.0F);
		check(1.0);
		check(1.0L);
	}

	TEST(OracleReferences, LongDoubleRangeRounding)
	{
		using Limits		= std::numeric_limits<long double>;
		constexpr auto tiny = Limits::denorm_min();
		constexpr auto next = 1.0L + Limits::epsilon();
		EXPECT_EQ(mpfr_reference("mul", tiny, next, 0.0L, FE_UPWARD), 2 * tiny);
		EXPECT_EQ(mpfr_reference("mul", -tiny, next, 0.0L, FE_DOWNWARD), -2 * tiny);
		EXPECT_TRUE(same_value(mpfr_reference("mul", -tiny, 0.75L, 0.0L, FE_TOWARDZERO), -0.0L));
		EXPECT_EQ(mpfr_reference("lerp", Limits::min(), tiny, 1.0L - Limits::epsilon() / 2), tiny);
		EXPECT_EQ(mpfr_reference("mul", Limits::max(), next, 0.0L, FE_DOWNWARD), Limits::max());
		EXPECT_EQ(mpfr_reference("mul", -Limits::max(), next, 0.0L, FE_UPWARD), -Limits::max());
		EXPECT_EQ(mpfr_reference("mul", Limits::max(), next, 0.0L, FE_TOWARDZERO), Limits::max());
		EXPECT_EQ(mpfr_reference("mul", Limits::max(), next), Limits::infinity());
	}

	TEST(OracleReferences, SoftFloatLongDouble)
	{
		constexpr long double epsilon = std::numeric_limits<long double>::epsilon();
		constexpr long double x		  = 1 + epsilon;
		constexpr long double z		  = (1 - epsilon) / 2;
		EXPECT_EQ(independent_reference("sqrt", 4.0L).value, 2.0L);
		EXPECT_EQ(independent_reference("remainder", 7.0L, 4.0L).value, -1.0L);
		EXPECT_EQ(independent_reference("add", 1.0L, epsilon / 2, 0.0L, FE_UPWARD).value, x);
		EXPECT_EQ(independent_reference("fma", x, x / 2, z).value, x);
		EXPECT_EQ(independent_reference("fma", x, x / 2, z, FE_DOWNWARD).value, 1.0L);
		EXPECT_TRUE(std::signbit(independent_reference("fma", -1.0L, 1.0L, 1.0L, FE_DOWNWARD).value));
	}

	TEST(OracleReferences, SoftFloatConversions)
	{
		constexpr double midpoint = 1.0 + 0x1p-24;
		EXPECT_EQ(softfloat_convert(midpoint, FE_TONEAREST), 1.0F);
		EXPECT_EQ(softfloat_convert(midpoint, FE_UPWARD), 0x1.000002p+0F);
		EXPECT_EQ(softfloat_convert(-midpoint, FE_DOWNWARD), -0x1.000002p+0F);
		EXPECT_EQ(softfloat_convert(0x1.000002p+0F, FE_TONEAREST), 0x1.000002p+0);
	}

	TEST(GammaOracle, HalfIntegersAndReflection)
	{
		EXPECT_EQ(independent_reference("tgamma", 0.5).source, "Johansson GMP");
		EXPECT_EQ(johansson_gamma(0.5, GammaFunction::gamma, FE_TONEAREST), 0x1.c5bf891b4ef6bp+0);
		EXPECT_EQ(johansson_gamma(0.5, GammaFunction::gamma, FE_DOWNWARD), 0x1.c5bf891b4ef6ap+0);
		EXPECT_EQ(johansson_gamma(-0.5, GammaFunction::gamma, FE_UPWARD), -0x1.c5bf891b4ef6ap+1);
		EXPECT_EQ(johansson_gamma(0.5, GammaFunction::log_abs_gamma, FE_UPWARD), 0x1.250d048e7a1bep-1);
		EXPECT_EQ(johansson_gamma(-172.5, GammaFunction::gamma, FE_TOWARDZERO), -0x0.00034c5324099p-1022);
		EXPECT_EQ(johansson_gamma(-0x1.ff8p+0, GammaFunction::log_abs_gamma, FE_TONEAREST), 0x1.6301ce8b47eadp+2);
		EXPECT_EQ(johansson_gamma(-0x1.fffff00000001p+0, GammaFunction::log_abs_gamma, FE_TONEAREST), 0x1.a56efac529ab5p+3);
	}

	TEST(GammaOracle, PolesAndRangeLimits)
	{
		EXPECT_EQ(johansson_gamma(5.0F, GammaFunction::gamma, FE_UPWARD), 24.0F);
		EXPECT_EQ(johansson_gamma(-0.0, GammaFunction::gamma, FE_TONEAREST), -std::numeric_limits<double>::infinity());
		EXPECT_TRUE(std::isnan(johansson_gamma(-2.0, GammaFunction::gamma, FE_TONEAREST)));
		EXPECT_EQ(johansson_gamma(-2.0, GammaFunction::log_abs_gamma, FE_TONEAREST), std::numeric_limits<double>::infinity());
		EXPECT_EQ(johansson_gamma(172.0, GammaFunction::gamma, FE_DOWNWARD), std::numeric_limits<double>::max());

		constexpr long double tiny		 = std::numeric_limits<long double>::min();
		constexpr long double reciprocal = 1.0L / tiny;
		EXPECT_EQ(johansson_gamma(tiny, GammaFunction::gamma, FE_DOWNWARD), std::nextafter(reciprocal, 0.0L));
		EXPECT_EQ(johansson_gamma(tiny, GammaFunction::gamma, FE_UPWARD), reciprocal);
	}
} // namespace
