#include "mpfr_pow_common.hpp"
#include "pow_adversarial_modes.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	template <typename T>
	int run_search(int argc, char ** argv, std::string_view function_name)
	{
		const std::string mode		  = ccm::test::oracle::option_value(argc, argv, "--mode=").value_or("random-bit-pattern");
		const std::string output_path = ccm::test::oracle::option_value(argc, argv, "--json-output=").value_or("pow-search-results.json");
		const std::uint64_t seed	  = ccm::test::oracle::parse_option_or<std::uint64_t>(
			ccm::test::oracle::option_value(argc, argv, "--seed="),
			[](const std::string & value)
			{
				return std::stoull(value);
			},
			0xBAD5EEDULL);
		const std::size_t count = ccm::test::oracle::parse_option_or<std::size_t>(
			ccm::test::oracle::option_value(argc, argv, "--count="),
			[](const std::string & value)
			{
				return static_cast<std::size_t>(std::stoull(value));
			},
			4096);
		const std::uint64_t max_ulp = ccm::test::oracle::parse_option_or<std::uint64_t>(
			ccm::test::oracle::option_value(argc, argv, "--max-ulp="),
			[](const std::string & value)
			{
				return std::stoull(value);
			},
			4);
		const mpfr_prec_t precision = ccm::test::oracle::parse_option_or<mpfr_prec_t>(
			ccm::test::oracle::option_value(argc, argv, "--oracle-precision="),
			[](const std::string & value)
			{
				return static_cast<mpfr_prec_t>(std::stoul(value));
			},
			256);

		const auto paths = ccm::test::oracle::parse_paths(argc, argv, ccm::test::pow_path::parse_path);
		if (paths.size() != 1)
		{
			std::cerr << "Pow search requires a single validation path\n";
			return 2;
		}

		const auto path	   = paths.front();
		const auto support = ccm::test::pow_path::path_is_supported<T>(path);
		if (!support.supported)
		{
			std::cout << "SKIP path=" << ccm::test::pow_path::path_name(path) << " reason=" << support.skip_reason << '\n';
			return 2;
		}

		const auto cases = ccm::test::oracle::adversarial::build_search_cases<T>(mode, seed, count);
		if (cases.empty())
		{
			std::cerr << "No search cases for --mode=" << mode << " --count=" << count << '\n';
			return 2;
		}

		const auto path_name = ccm::test::pow_path::path_name(path);
		const auto fn		 = [path](T base, T exponent)
		{
			return ccm::test::pow_path::invoke(path, base, exponent);
		};

		std::vector<ccm::test::oracle::failure_record<T>> failures;
		ccm::test::oracle::run_summary<T> summary;

		for (const auto & test_case : cases)
		{
			if (auto failure =
					ccm::test::oracle::evaluate_case(test_case, function_name, path_name, path, fn, precision, max_ulp, summary, /*target_ulp=*/0, seed, mode))
			{
				failures.push_back(*failure);
			}
		}

		if (summary.case_count == 0)
		{
			std::cerr << "No eligible cases for path=" << path_name << '\n';
			return 2;
		}

		std::sort(failures.begin(),
				  failures.end(),
				  [](const auto & lhs, const auto & rhs)
				  {
					  return lhs.ulp_distance > rhs.ulp_distance;
				  });

		const std::string meta_path = output_path + ".meta.json";
		{
			std::ofstream meta(meta_path, std::ios::trunc);
			meta << "{\n";
			meta << "  \"search_mode\": \"" << mode << "\",\n";
			meta << "  \"seed\": " << seed << ",\n";
			meta << "  \"path\": \"" << path_name << "\",\n";
			meta << "  \"configuration_name\": \"" << ccm::test::oracle::configuration_name() << "\",\n";
			meta << "  \"oracle_policy\": \"" << ccm::test::oracle::majority_policy(summary.independent_source) << "\",\n";
			meta << "  \"compiler\": \"" << ccm::test::oracle::json_escape(ccm::test::oracle::compiler_id()) << "\",\n";
			meta << "  \"platform\": \"" << ccm::test::oracle::platform_id() << "\",\n";
			meta << "  \"optimization_mode\": \"" << ccm::test::oracle::optimization_mode() << "\",\n";
			meta << "  \"timestamp\": \"" << ccm::test::oracle::utc_timestamp() << "\"\n";
			meta << "}\n";
		}
		ccm::test::oracle::write_failure_json(output_path, failures);
		std::cout << "wrote " << failures.size() << " candidate failures to " << output_path << " meta=" << meta_path << '\n';
		return ccm::test::oracle::has_hard_oracle_failure(failures) ? 1 : 0;
	}
} // namespace

int main(int argc, char ** argv)
{
	const auto type = ccm::test::oracle::option_value(argc, argv, "--type=").value_or("double");
	if (type == "float")
	{
		return run_search<float>(argc, argv, "ccm::powf");
	}

	if (type == "double")
	{
		return run_search<double>(argc, argv, "ccm::pow");
	}

	std::cerr << "Invalid --type value '" << type << "'\n";
	return 2;
}
