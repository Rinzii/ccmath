#include "cross_libm_common.hpp"
#include "mpfr_pow_common.hpp"
#include "pow_cases.hpp"
#include "utils/pow_path_dispatch.hpp"

#include <cfenv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{
	namespace cross_libm = ccm::test::oracle::cross_libm;
	namespace pow_cases	 = ccm::test::oracle::pow_cases;
	using ccm::test::oracle::cross_libm::disagreement_kind;

	std::vector<ccm::test::oracle::pow_case<double>> build_corpus(ccm::test::oracle::campaign_mode mode)
	{
		auto cases = pow_cases::build_double_cases(pow_cases::corpus::structured, mode, pow_cases::default_seed<double>);
		if (mode == ccm::test::oracle::campaign_mode::extended)
		{
			for (double base : {0.5, 1.0, 2.0, -2.0, 1e-300, 1e300})
			{
				for (double exponent : {-3.0, -0.5, 0.0, 0.5, 2.0, 10.0})
				{
					cases.push_back({base, exponent, "extended cross-libm matrix"});
				}
			}
		}

		return cases;
	}
} // namespace

int main(int argc, char ** argv)
{
	const std::string corpus		= ccm::test::oracle::option_value(argc, argv, "--corpus=").value_or("quick");
	const std::string format		= ccm::test::oracle::option_value(argc, argv, "--format=").value_or("json");
	const std::string output		= ccm::test::oracle::option_value(argc, argv, "--output=").value_or("cross-libm-pow.json");
	const bool fail_on_disagreement = ccm::test::oracle::has_flag(argc, argv, "--fail-on-disagreement");

	if (corpus != "quick" && corpus != "extended")
	{
		std::cerr << "Invalid --corpus value '" << corpus << "'\n";
		return 2;
	}

	if (format != "json" && format != "csv")
	{
		std::cerr << "Invalid --format value '" << format << "'\n";
		return 2;
	}

	const auto mode				   = corpus == "quick" ? ccm::test::oracle::campaign_mode::quick : ccm::test::oracle::campaign_mode::extended;
	const auto cases			   = build_corpus(mode);
	std::size_t disagreement_count = 0;
	std::size_t unresolved_count   = 0;
	std::size_t record_count	   = 0;

	std::ofstream out(output, std::ios::trunc);
	if (format == "csv")
	{
		out << std::setprecision(std::numeric_limits<double>::max_digits10);
		out << "base,exponent,backend_a,backend_b,kind,result_a,result_b,mpfr,independent_source,independent,majority\n";
	}
	else
	{
		out << "[\n";
	}

	for (const auto & sample : cases)
	{
		const double base	  = sample.base;
		const double exponent = sample.exponent;

		const auto system  = std::pow(base, exponent);
		const auto generic = ccm::test::pow_path::invoke(ccm::test::pow_path::validation_path::generic_runtime, base, exponent);

		const int rounding	   = std::fegetround();
		const double mpfr	   = ccm::test::oracle::mpfr_reference("pow", base, exponent, 0.0, rounding);
		const auto independent = ccm::test::oracle::independent_reference("pow", base, exponent, 0.0, rounding);
		const auto vote		   = ccm::test::oracle::compare_references("pow", generic, mpfr, independent, base, exponent, 0.0, rounding);
		if (!vote.expected)
		{
			++unresolved_count;
		}

		const auto kind = cross_libm::classify(system, generic);
		if (kind != disagreement_kind::exact_match)
		{
			++disagreement_count;
		}
		else if (vote.agreement == ccm::test::oracle::Agreement::unanimous)
		{
			continue;
		}

		++record_count;
		if (format == "csv")
		{
			out << base << ',' << exponent << ",std_pow,ccmath_generic," << cross_libm::disagreement_name(kind) << ',' << system << ',' << generic << ','
				<< mpfr << ',' << independent.source << ',' << independent.value << ',';
			if (vote.expected)
			{
				out << *vote.expected;
			}

			out << '\n';
			continue;
		}

		if (record_count > 1)
		{
			out << ",\n";
		}

		out << "  {\n";
		out << "    \"base_bits\": \"" << ccm::test::oracle::bits_hex(base) << "\",\n";
		out << "    \"exponent_bits\": \"" << ccm::test::oracle::bits_hex(exponent) << "\",\n";
		out << "    \"backend_a\": \"std_pow\",\n";
		out << "    \"backend_b\": \"ccmath_generic\",\n";
		out << "    \"kind\": \"" << cross_libm::disagreement_name(kind) << "\",\n";
		out << "    \"result_a_bits\": \"" << ccm::test::oracle::bits_hex(system) << "\",\n";
		out << "    \"result_b_bits\": \"" << ccm::test::oracle::bits_hex(generic) << "\",\n";
		out << "    \"mpfr_bits\": \"" << ccm::test::oracle::bits_hex(mpfr) << "\",\n";
		out << "    \"independent_source\": \"" << independent.source << "\",\n";
		out << "    \"independent_bits\": \"" << ccm::test::oracle::bits_hex(independent.value) << "\",\n";
		out << "    \"majority_bits\": ";
		if (vote.expected)
		{
			out << '"' << ccm::test::oracle::bits_hex(*vote.expected) << "\"\n";
		}
		else
		{
			out << "null\n";
		}

		out << "  }";
	}

	if (format != "csv")
	{
		out << "\n]\n";
	}

	out.close();
	if (!out)
	{
		std::cerr << "Could not write " << output << '\n';
		return 1;
	}

	std::cout << "cross-libm pow corpus=" << corpus << " backends=std_pow,ccmath_generic cases=" << cases.size() << " disagreements=" << disagreement_count
			  << " unresolved=" << unresolved_count << " output=" << output << '\n';
	return unresolved_count > 0 || (fail_on_disagreement && disagreement_count > 0) ? 1 : 0;
}
