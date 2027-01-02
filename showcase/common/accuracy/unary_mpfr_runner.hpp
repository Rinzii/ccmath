#pragma once

#include "corpus.hpp"

#include <crmath.h>
#include <mpfr.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ccm::showcase::accuracy
{
	using bits = std::uint64_t;

	[[nodiscard]] bits softfloat_sqrt(bits input) noexcept;

	inline bits distance(bits actual, bits expected)
	{
		if (actual == expected)
		{
			return 0;
		}

		constexpr bits sign = bits{1} << 63;
		constexpr bits inf	= 0x7ff0'0000'0000'0000ULL;
		if (((actual ^ expected) & sign) || (actual & ~sign) >= inf || !(expected & ~sign))
		{
			return std::numeric_limits<bits>::max();
		}

		return actual > expected ? actual - expected : expected - actual;
	}

	inline int run(std::string_view function, std::string_view backend, double (*evaluate)(double), const std::optional<std::string> & log_prefix)
	{
		const bool root	  = function == "sqrt";
		const auto inputs = root ? std::span<const double>(sqrt_corpus) : std::span<const double>(sin_corpus);
		const char * path = backend == "ccmath" ? "public_default" : "gcem";
		std::ofstream events;
		if (log_prefix)
		{
			events.open(*log_prefix + "." + path + ".json");
			if (!events)
			{
				return 2;
			}

			events << "[\n";
		}

		// Use the same precision as double so we only round once.
		mpfr_t x, y;
		mpfr_inits2(std::numeric_limits<double>::digits, x, y, static_cast<mpfr_ptr>(nullptr));
		bits largest{};
		std::size_t failures{};

		for (const double value : inputs)
		{
			mpfr_set_d(x, value, MPFR_RNDN);
			if (root)
			{
				mpfr_sqrt(y, x, MPFR_RNDN);
			}
			else
			{
				mpfr_sin(y, x, MPFR_RNDN);
			}

			const auto expected	 = std::bit_cast<bits>(mpfr_get_d(y, MPFR_RNDN));
			const auto input	 = std::bit_cast<bits>(value);
			const auto reference = root ? softfloat_sqrt(input) : std::bit_cast<bits>(cr_sin(value));
			const auto actual	 = std::bit_cast<bits>(evaluate(value));
			const auto error	 = distance(actual, expected);
			largest				 = std::max(largest, error);
			if (reference == expected && error <= 4)
			{
				continue;
			}

			if (log_prefix)
			{
				if (failures)
				{
					events << ",\n";
				}

				events << "  {\"path\":\"" << path << "\",\"input_bits\":\"" << input << "\",\"actual_bits\":\"" << actual << "\",\"expected_bits\":\""
					   << expected << "\",\"ulp_distance\":" << error << ",\"event_kind\":\""
					   << (reference == expected ? "mpfr_hard_failure" : "reference_disagreement") << "\"}";
			}

			++failures;
		}

		mpfr_clears(x, y, static_cast<mpfr_ptr>(nullptr));
		if (log_prefix)
		{
			events << "\n]\n";
			events.close();
			if (!events)
			{
				return 2;
			}
		}

		std::cout << "accuracy function=" << function << " backend=" << backend << " path=" << path << " independent=" << (root ? "SoftFloat" : "CORE-MATH")
				  << " cases=" << inputs.size() << " failures=" << failures << " max_ulp=" << largest << '\n';
		return failures ? 1 : 0;
	}
} // namespace ccm::showcase::accuracy
