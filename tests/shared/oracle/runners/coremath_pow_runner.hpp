#pragma once

#include "oracle/coremath_pow_common.hpp"
#include "oracle/pow_cases.hpp"

#include <cstdint> // IWYU pragma: keep
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace ccm::test::oracle::pow_coremath
{
	using ccm::test::pow_path::validation_path;

	template <typename T>
	struct traits;

	template <>
	struct traits<double>
	{
		static constexpr std::string_view function_name	 = "ccm::pow";
		static constexpr std::string_view summary_prefix = "coremath-pow-double-";
	};

	template <>
	struct traits<float>
	{
		static constexpr std::string_view function_name	 = "ccm::powf";
		static constexpr std::string_view summary_prefix = "coremath-powf-";
	};

	template <typename T>
	inline bool run_path(validation_path path, std::vector<pow_case<T>> const & cases, std::vector<int> const & rounding_modes, std::uint64_t seed,
						 campaign_mode mode, std::vector<std::string> const & domains_covered, std::vector<std::string> const & domains_skipped,
						 std::vector<failure_record<T>> & events, run_summary<T> & summary)
	{
		return run_path_campaign<T>(
			path,
			summary,
			traits<T>::summary_prefix,
			[&](run_summary<T> & path_summary)
			{
				for (auto const & test_case : cases)
				{
					if (skip_pow_case(path, test_case.base, test_case.exponent))
					{
						path_summary.skipped_count += rounding_modes.size();
						continue;
					}

					evaluate_case_all_modes(
						test_case,
						traits<T>::function_name,
						pow_path::path_name(path),
						rounding_modes,
						[path](T base, T exponent)
						{
							return pow_path::invoke(path, base, exponent);
						},
						path_summary,
						events,
						seed,
						{},
						&events);
				}
			},
			[&](run_summary<T> const & path_summary, std::uint64_t elapsed_ms)
			{
				return make_campaign_report<T>(pow_path::path_name(path), mode, path_summary, seed, elapsed_ms, domains_covered, domains_skipped);
			},
			[&](auto const & report, std::string const & summary_path)
			{
				std::cout << "path=" << report.path << " configuration=" << report.configuration_name << " cases=" << report.case_count
						  << " skipped=" << report.skipped_count << " max_ulp=" << report.max_observed_ulp << " failures=" << report.failure_count
						  << " elapsed_ms=" << report.elapsed_ms << " summary=" << summary_path << '\n';
			});
	}

	template <typename T>
	inline int run_campaign(int argc, char ** argv)
	{
		auto const mode			 = parse_mode(option_value(argc, argv, "--mode="));
		auto const output_path	 = resolve_event_log_path(argc, argv);
		auto const domain_raw	 = option_value(argc, argv, "--domain=");
		std::uint64_t const seed = parse_option_or<std::uint64_t>(
			option_value(argc, argv, "--seed="),
			[](std::string const & value)
			{
				return std::stoull(value);
			},
			pow_cases::default_seed<T>);

		const auto rounding_modes = parse_rounding_modes(argc, argv);
		const auto paths		  = parse_paths(argc, argv, pow_path::parse_path);
		if (!mode || paths.empty() || rounding_modes.empty())
		{
			return 2;
		}

		std::vector<std::string> domains_covered;
		std::vector<std::string> domains_skipped;
		const auto cases = pow_cases::build_cases<T>(pow_cases::corpus::finite, *mode, domain_raw, seed, domains_covered, domains_skipped);
		if (cases.empty())
		{
			return 2;
		}

		std::vector<failure_record<T>> events;

		std::cout << "coremath pow campaign type=" << scalar_type_name<T>() << " mode=" << mode_name(*mode) << " fma=" << fma_status()
				  << " configuration=" << configuration_name() << " cases=" << cases.size() << " rounding_modes=" << rounding_modes.size() << '\n';

		for (validation_path path : paths)
		{
			run_summary<T> summary;
			if (!run_path(path, cases, rounding_modes, seed, *mode, domains_covered, domains_skipped, events, summary))
			{
				return 2;
			}
		}

		print_hard_failures(events);
		if (output_path.has_value())
		{
			write_failure_json(*output_path, events);
			std::cout << "oracle event log: " << *output_path << " events=" << events.size()
					  << " hard_failures=" << (has_hard_oracle_failure(events) ? "yes" : "no") << '\n';
		}

		return has_hard_oracle_failure(events) ? 1 : 0;
	}

} // namespace ccm::test::oracle::pow_coremath
