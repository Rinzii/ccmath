#include "utils/pow_path_dispatch.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>

namespace
{
	template <typename T>
	void SmokePath(ccm::test::pow_path::validation_path path)
	{
		const auto support = ccm::test::pow_path::path_is_supported<T>(path);
		if (!support.supported)
		{
			GTEST_SKIP() << support.skip_reason;
		}

		const auto report = ccm::test::pow_path::make_configuration_report<T>(path);
		ccm::test::pow_path::print_configuration_banner(report);

		const std::array<T, 3> bases	 = {static_cast<T>(2), static_cast<T>(0.5), static_cast<T>(1.25)};
		const std::array<T, 3> exponents = {static_cast<T>(3), static_cast<T>(-2), static_cast<T>(0.5)};

		for (T base : bases)
		{
			for (T exponent : exponents)
			{
				const T result = ccm::test::pow_path::invoke(path, base, exponent);
				EXPECT_TRUE(std::isfinite(result));
				EXPECT_GT(result, T{});
			}
		}
	}
} // namespace

TEST(PowPathConfig, PublicDefaultDouble)
{
	SmokePath<double>(ccm::test::pow_path::validation_path::public_default);
}

TEST(PowPathConfig, GenericRuntimeDouble)
{
	SmokePath<double>(ccm::test::pow_path::validation_path::generic_runtime);
}

TEST(PowPathConfig, GenericModeledDomainDouble)
{
	SmokePath<double>(ccm::test::pow_path::validation_path::generic_modeled_domain);
}

TEST(PowPathConfig, PublicDefaultFloat)
{
	SmokePath<float>(ccm::test::pow_path::validation_path::public_default);
}

TEST(PowPathConfig, GenericRuntimeFloat)
{
	SmokePath<float>(ccm::test::pow_path::validation_path::generic_runtime);
}

TEST(PowPathConfig, GenericModeledDomainFloat)
{
	SmokePath<float>(ccm::test::pow_path::validation_path::generic_modeled_domain);
}

TEST(PowPathConfig, PublicAndKernelAgree)
{
	for (double x : {0.25, 0.75, 1.25, 1.75})
	{
		for (double y : {-12.5, -1.0, 0.5, 1.0, 3.25})
		{
			using namespace ccm::test::pow_path;
			EXPECT_EQ(invoke(validation_path::public_default, x, y), invoke(validation_path::generic_runtime, x, y));
			const auto xf = static_cast<float>(x);
			const auto yf = static_cast<float>(y);
			EXPECT_EQ(invoke(validation_path::public_default, xf, yf), invoke(validation_path::generic_runtime, xf, yf));
		}
	}
}
