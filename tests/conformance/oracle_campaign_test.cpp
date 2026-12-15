#include "oracle/cross_libm_common.hpp"
#include "oracle/oracle_campaign_common.hpp"
#include "oracle/pow_adversarial_modes.hpp"
#include "oracle/pow_cases.hpp"
#include "utils/pow_path_dispatch.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace oracle = ccm::test::oracle;

TEST(OracleCampaign, RejectsUnknownPaths)
{
	char argument[] = "--path=generic,missing";
	char * argv[]	= {nullptr, argument};
	EXPECT_TRUE(oracle::parse_paths(2, argv, ccm::test::pow_path::parse_path).empty());
}

TEST(OracleCampaign, UnitIntervalGeneratesCases)
{
	std::vector<std::string> covered;
	std::vector<std::string> skipped;
	const auto cases =
		oracle::pow_cases::build_cases<float>(oracle::pow_cases::corpus::structured, oracle::campaign_mode::quick, "unit-interval", 0, covered, skipped);
	ASSERT_EQ(covered, std::vector<std::string>{"unit-interval"});
	ASSERT_FALSE(cases.empty());

	bool interior = false;

	for (const auto & sample : cases)
	{
		EXPECT_GE(sample.base, 0.0F);
		EXPECT_LE(sample.base, 1.0F);
		interior = interior || (sample.base > 0.0F && sample.base < 1.0F);
	}

	EXPECT_TRUE(interior);
}

TEST(OracleCampaign, RejectsUnknownDomains)
{
	std::vector<std::string> covered;
	std::vector<std::string> skipped;
	const auto cases = oracle::pow_cases::build_cases<float>(
		oracle::pow_cases::corpus::structured, oracle::campaign_mode::quick, "mantissa-sweep,missing", 0, covered, skipped);
	EXPECT_TRUE(cases.empty());
	EXPECT_TRUE(covered.empty());
}

TEST(OracleCampaign, RejectsInvalidModes)
{
	EXPECT_FALSE(oracle::parse_mode("unknown"));
	EXPECT_EQ(oracle::parse_mode("full"), oracle::campaign_mode::release);
	char argument[] = "--rounding-modes=nearest,";
	char * argv[]	= {nullptr, argument};
	EXPECT_TRUE(oracle::parse_rounding_modes(2, argv).empty());
}

TEST(OracleCampaign, SubnormalOutput)
{
	const auto floats  = oracle::adversarial::build_search_cases<float>("subnormal-output", 0, 128);
	const auto doubles = oracle::adversarial::build_search_cases<double>("subnormal-output", 0, 128);
	ASSERT_EQ(floats.size(), 128U);
	ASSERT_EQ(doubles.size(), 128U);

	for (const auto & sample : floats)
	{
		ASSERT_EQ(std::fpclassify(std::pow(sample.base, sample.exponent)), FP_SUBNORMAL);
	}

	for (const auto & sample : doubles)
	{
		ASSERT_EQ(std::fpclassify(std::pow(sample.base, sample.exponent)), FP_SUBNORMAL);
	}
}

TEST(OracleCampaign, ClassifiesExceptionalResults)
{
	using oracle::cross_libm::classify;
	using oracle::cross_libm::disagreement_kind;
	const double nan	  = std::numeric_limits<double>::quiet_NaN();
	const double infinity = std::numeric_limits<double>::infinity();

	EXPECT_EQ(classify(nan, nan), disagreement_kind::exact_match);
	EXPECT_EQ(classify(nan, -nan), disagreement_kind::nan_sign);
	EXPECT_EQ(classify(0.0, -0.0), disagreement_kind::signed_zero);
	EXPECT_EQ(classify(infinity, infinity), disagreement_kind::exact_match);
	EXPECT_EQ(classify(infinity, -infinity), disagreement_kind::exceptional_policy);
	EXPECT_EQ(classify(nan, 1.0), disagreement_kind::exceptional_policy);
	EXPECT_EQ(classify(1.0, 2.0), disagreement_kind::ulp_ordinary);
}

TEST(OracleCampaign, OnlyModeledPathRequiresPositiveFiniteInputs)
{
	using ccm::test::pow_path::validation_path;
	EXPECT_FALSE(oracle::skip_pow_case(validation_path::generic_runtime, -2.0, 3.0));
	EXPECT_FALSE(oracle::skip_pow_case(validation_path::runtime_no_builtin, -2.0, 0.5));
	EXPECT_TRUE(oracle::skip_pow_case(validation_path::generic_modeled_domain, -2.0, 3.0));
	EXPECT_FALSE(oracle::skip_pow_case(validation_path::generic_modeled_domain, 2.0, 3.0));
}

TEST(OracleCampaign, FloatNeighborhoodUsesBothSidesOfNegativeSeeds)
{
	const auto cases = oracle::adversarial::build_search_cases<float>("nextafter-neighborhood", 0, 1);
	bool below		 = false;
	bool above		 = false;

	for (const auto & sample : cases)
	{
		if (sample.exponent == 3.0F)
		{
			below = below || sample.base == std::nextafter(-1.0F, -2.0F);
			above = above || sample.base == std::nextafter(-1.0F, 0.0F);
		}
	}

	EXPECT_TRUE(below);
	EXPECT_TRUE(above);
}
