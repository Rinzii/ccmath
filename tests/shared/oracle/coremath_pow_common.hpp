#pragma once

#include "coremath_oracle_harness.hpp"

#include <crmath.h>

#include <cstdint>
#include <optional>
#include <type_traits>

namespace ccm::test::oracle
{
	template <typename T>
	inline T coremath_pow_reference(T base, T exponent)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return cr_powf(base, exponent);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return cr_pow(base, exponent);
		}
		else
		{
			return static_cast<T>(cr_pow(static_cast<double>(base), static_cast<double>(exponent)));
		}
	}

	template <typename T>
	inline T mpfr_pow_in_mode(T base, T exponent, int mode)
	{
		return mpfr_reference("pow", base, exponent, T{}, mode);
	}

	template <typename T, typename Fn>
	inline std::optional<failure_record<T>> evaluate_case_in_mode(const pow_case<T> & test_case, std::string_view function_name, std::string_view path_name,
																  int rounding_mode, Fn fn, run_summary<T> & summary, std::uint64_t seed = 0,
																  std::string_view search_mode = {}, std::vector<failure_record<T>> * event_log = nullptr)
	{
		return evaluate_binary_coremath_case_in_mode(test_case,
													 function_name,
													 path_name,
													 rounding_mode,
													 fn,
													 coremath_pow_reference<T>,
													 is_coremath_oracle_case<T>,
													 mpfr_pow_in_mode<T>,
													 summary,
													 seed,
													 search_mode,
													 "bit-exact mismatch vs CORE-MATH cr_pow",
													 event_log);
	}

	template <typename T, typename Fn>
	inline void evaluate_case_all_modes(const pow_case<T> & test_case, std::string_view function_name, std::string_view path_name,
										const std::vector<int> & rounding_modes, Fn fn, run_summary<T> & summary, std::vector<failure_record<T>> & failures,
										std::uint64_t seed = 0, std::string_view search_mode = {}, std::vector<failure_record<T>> * event_log = nullptr)
	{
		evaluate_binary_coremath_case_all_modes(test_case,
												function_name,
												path_name,
												rounding_modes,
												fn,
												coremath_pow_reference<T>,
												is_coremath_oracle_case<T>,
												mpfr_pow_in_mode<T>,
												summary,
												failures,
												seed,
												search_mode,
												"bit-exact mismatch vs CORE-MATH cr_pow",
												event_log);
	}
} // namespace ccm::test::oracle
