#pragma once

#include "oracle_campaign_common.hpp"
#include "powf_exhaustive_domains.hpp"
#include "utils/worst_case_samples.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace ccm::test::oracle::pow_cases
{
	template <typename T>
	inline constexpr std::uint64_t default_seed = std::is_same_v<T, float> ? 0xFACEB00CU : 0xC0DEC0FFEEULL;

	enum class corpus
	{
		structured,
		finite,
	};

	template <typename T>
	bool eligible(corpus selection, T base, T exponent)
	{
		return selection == corpus::structured || is_coremath_oracle_case(base, exponent);
	}

	inline std::vector<pow_case<double>> build_double_cases(corpus selection, campaign_mode mode, std::uint64_t seed)
	{
		std::vector<pow_case<double>> cases;
		auto maybe_add = [&](double base, double exponent, const char * provenance)
		{
			if (eligible(selection, base, exponent))
			{
				cases.push_back({base, exponent, provenance});
			}
		};

		for (const auto & legacy_case : ccm::test::worst_case::kPowDoubleHard)
		{
			maybe_add(legacy_case.base, legacy_case.exponent, legacy_case.provenance);
		}

		const std::array special_bases = {
			-std::numeric_limits<double>::infinity(),
			-1.0,
			-0.0,
			0.0,
			std::numeric_limits<double>::denorm_min(),
			std::numeric_limits<double>::min(),
			1.0,
			std::nextafter(1.0, 0.0),
			std::numeric_limits<double>::max(),
			std::numeric_limits<double>::infinity(),
		};
		constexpr std::array special_exponents = {
			-std::numeric_limits<double>::infinity(),
			-3.0,
			-1.0,
			-0.0,
			0.0,
			0.5,
			2.0,
			3.0,
			std::numeric_limits<double>::infinity(),
		};

		for (double base : special_bases)
		{
			for (double exponent : special_exponents)
			{
				maybe_add(base, exponent, "special-value matrix");
			}
		}

		for (const double base : {
				 std::nextafter(1.0, 0.0),
				 1.0,
				 std::nextafter(1.0, std::numeric_limits<double>::infinity()),
				 std::nextafter(-1.0, -std::numeric_limits<double>::infinity()),
				 -1.0,
				 std::nextafter(-1.0, 0.0),
			 })
		{
			for (double exponent : {-3.5, -1.5, -0.5, 0.5, 1.5, 3.5, 0x1.fffffffffffffp52, 0x1.0p53})
			{
				maybe_add(base, exponent, "near +/-1 boundary campaign");
			}
		}

		const int bucket_step = (mode == campaign_mode::quick) ? 16 : 1;

		for (int bucket = 0; bucket < 128; bucket += bucket_step)
		{
			const double boundary = 1.0 + static_cast<double>(bucket) / 128.0;
			maybe_add(boundary, -10.0, "range-reduction boundary: exact bucket edge");
			maybe_add(std::nextafter(boundary, 0.0), -10.0, "range-reduction boundary: previous representable");
			maybe_add(std::nextafter(boundary, std::numeric_limits<double>::infinity()), 10.0, "range-reduction boundary: next representable");
		}

		for (const int exp2_exponent : {-1022, -10, -1, 0, 1, 10, 1023})
		{
			const double base = std::ldexp(1.0, exp2_exponent);

			for (double exponent : {-1.0, -0.5, 2.0, 3.0})
			{
				maybe_add(base, exponent, "power-of-two campaign");
				maybe_add(std::nextafter(base, 0.0), exponent, "nextafter neighborhood below power-of-two");
				maybe_add(std::nextafter(base, std::numeric_limits<double>::infinity()), exponent, "nextafter neighborhood above power-of-two");
			}
		}

		for (double exponent : {-3.0, -2.0, -1.0, 1.0, 2.0, 3.0, 0x1.fffffffffffffp52, 0x1.0p53})
		{
			maybe_add(-2.0, exponent, "negative base with integer exponent campaign");
		}

		for (double exponent : {0.5, 1.5, 3.5, std::nextafter(1.0, 2.0), std::nextafter(2.0, 1.0)})
		{
			maybe_add(-2.0, exponent, "negative base near non-integer exponent boundary");
		}

		for (const auto exponent : {1023.0, std::nextafter(1024.0, 0.0), 1024.0, 1025.0})
		{
			maybe_add(2.0, exponent, "overflow-threshold campaign");
		}

		for (const auto exponent : {-1074.0, -1075.0, -1076.0})
		{
			maybe_add(2.0, exponent, "underflow-threshold campaign");
		}

		const std::size_t random_count = mode == campaign_mode::quick ? 512 : (mode == campaign_mode::extended ? 4096 : 16384);
		std::vector<pow_case<double>> random_cases;
		add_random_cases(random_cases, seed, random_count, "deterministic random bit-pattern campaign");

		// Targeted random cases concentrate in the finite normal/subnormal result bands that the
		// full bit-pattern stream above almost never reaches: near-one bases with huge exponents,
		// over/underflow-adjacent scaled results, and integer/half-integer and negative-base
		// exponents. The seed is offset so the two streams do not correlate.
		add_targeted_random_cases(random_cases, seed ^ 0x9E3779B97F4A7C15ULL, random_count * 2, "targeted finite-band random campaign");

		for (auto & test_case : random_cases)
		{
			if (eligible(selection, test_case.base, test_case.exponent))
			{
				cases.push_back(std::move(test_case));
			}
		}

		return cases;
	}

	inline std::vector<pow_case<float>> build_float_cases(corpus selection, campaign_mode mode, const std::vector<std::string_view> & domain_filter,
														  std::uint64_t seed, std::vector<std::string> & domains_covered,
														  std::vector<std::string> & domains_skipped)
	{
		std::vector<pow_case<float>> cases;
		auto maybe_add = [&](float base, float exponent, const char * provenance)
		{
			if (eligible(selection, base, exponent))
			{
				cases.push_back({base, exponent, provenance});
			}
		};

		auto add_structured = [&]
		{
			for (const auto & hard_case : ccm::test::worst_case::kPowFloatHard)
			{
				maybe_add(hard_case.base, hard_case.exponent, hard_case.provenance);
			}

			const std::array special_bases = {
				-std::numeric_limits<float>::infinity(),
				-1.0F,
				-0.0F,
				0.0F,
				std::numeric_limits<float>::denorm_min(),
				std::numeric_limits<float>::min(),
				1.0F,
				std::nextafter(1.0F, 0.0F),
				std::numeric_limits<float>::max(),
				std::numeric_limits<float>::infinity(),
			};
			constexpr std::array special_exponents = {
				-std::numeric_limits<float>::infinity(),
				-3.0F,
				-1.0F,
				-0.0F,
				0.0F,
				0.5F,
				2.0F,
				3.0F,
				std::numeric_limits<float>::infinity(),
			};

			for (float base : special_bases)
			{
				for (float exponent : special_exponents)
				{
					maybe_add(base, exponent, "special-value matrix");
				}
			}

			const int bucket_step = (mode == campaign_mode::quick) ? 16 : 1;

			for (int bucket = 0; bucket < 128; bucket += bucket_step)
			{
				const float boundary = 1.0F + static_cast<float>(bucket) / 128.0F;
				maybe_add(boundary, 10.0F, "range-reduction boundary: exact bucket edge");
				maybe_add(std::nextafter(boundary, 0.0F), -10.0F, "range-reduction boundary: previous representable");
				maybe_add(std::nextafter(boundary, std::numeric_limits<float>::infinity()), 10.0F, "range-reduction boundary: next representable");
			}

			const std::size_t random_count = mode == campaign_mode::quick ? 1024 : (mode == campaign_mode::extended ? 8192 : 32768);
			std::vector<pow_case<float>> random_cases;
			add_random_cases(random_cases, seed, random_count, "deterministic random bit-pattern campaign");

			for (auto & test_case : random_cases)
			{
				maybe_add(test_case.base, test_case.exponent, test_case.provenance.c_str());
			}
		};

		const auto sweep = [=](void (*generate)(campaign_mode, decltype(maybe_add)))
		{
			return [=]
			{
				generate(mode, maybe_add);
			};
		};

		struct domain
		{
			std::string_view name;
			std::function<void()> generate;
		};

		const domain domains[] = {
			{"structured-corpus", add_structured},
			{"mantissa-sweep", sweep(powf_domains::add_mantissa_sweep)},
			{"all-x-for-y", sweep(powf_domains::add_all_x_for_y)},
			{"all-y-for-x", sweep(powf_domains::add_all_y_for_x)},
			{"exponent-field-sweep", sweep(powf_domains::add_exponent_field_sweep)},
			{"subnormal-x", sweep(powf_domains::add_subnormal_x)},
			{"unit-interval", sweep(powf_domains::add_unit_interval)},
			{"negative-base", sweep(powf_domains::add_negative_base)},
			{"overflow-threshold", sweep(powf_domains::add_overflow_threshold)},
			{"underflow-threshold", sweep(powf_domains::add_underflow_threshold)},
		};

		for (const auto requested : domain_filter)
		{
			if (std::none_of(std::begin(domains),
							 std::end(domains),
							 [requested](const domain & entry)
							 {
								 return entry.name == requested;
							 }))
			{
				std::cerr << "Invalid --domain value '" << requested << "'\n";
				return {};
			}
		}

		for (const auto & entry : domains)
		{
			const auto before = cases.size();
			if (domain_filter.empty() || std::find(domain_filter.begin(), domain_filter.end(), entry.name) != domain_filter.end())
			{
				entry.generate();
			}

			auto & coverage = cases.size() > before ? domains_covered : domains_skipped;
			coverage.emplace_back(entry.name);
		}

		return cases;
	}

	template <typename T>
	std::vector<pow_case<T>> build_cases(corpus selection, campaign_mode mode, const std::optional<std::string> & domains, std::uint64_t seed,
										 std::vector<std::string> & covered, std::vector<std::string> & skipped)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			const auto filter = domains ? split_option_list(*domains) : std::vector<std::string_view>{};
			return build_float_cases(selection, mode, filter, seed, covered, skipped);
		}
		else
		{
			if (domains)
			{
				std::cerr << "--domain is only available for powf\n";
				return {};
			}

			covered.emplace_back(selection == corpus::structured ? "structured-binary64-corpus" : "finite-binary64-corpus");
			return build_double_cases(selection, mode, seed);
		}
	}
} // namespace ccm::test::oracle::pow_cases
