#pragma once

#include "oracle_campaign_common.hpp"

#include <mpfr.h>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <mutex>

namespace ccm::test::oracle::unary_oracle
{
	inline std::ofstream open_failure_log()
	{
#if defined(_MSC_VER)
		char filename[64]{};
		std::size_t length{};
		if (getenv_s(&length, filename, sizeof(filename), "CCMATH_ORACLE_FAILURE_FILE") == 0 && length > 1)
#else
		if (const char * filename = std::getenv("CCMATH_ORACLE_FAILURE_FILE"))
#endif
		{
			return std::ofstream(filename);
		}
		return {};
	}

	template <typename T, std::size_t N>
	void record_hard_failure(const std::array<T, N> & inputs, mpfr_rnd_t rounding, T actual, T expected)
	{
		static std::ofstream output = open_failure_log();
		static const bool enabled	= output.is_open();
		if (!enabled)
		{
			return;
		}

		static std::mutex mutex;
		const std::lock_guard<std::mutex> lock(mutex);
		output << "rounding=" << mpfr_print_rnd_mode(rounding) << " inputs=";

		for (const T input : inputs)
		{
			output << bits_hex(input) << ' ';
		}

		output << "actual=" << bits_hex(actual) << " expected=" << bits_hex(expected) << '\n';
	}
} // namespace ccm::test::oracle::unary_oracle
