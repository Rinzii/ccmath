#pragma once

#include "mpfr_scalar.hpp"
#include "oracle_campaign_common.hpp"
#include "references.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/ulp_distance.hpp"

#include <mpfr.h>

#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ccm::test::oracle
{
	// The reference rounds to the MPFR default rounding mode, which the sweep keeps in
	// lockstep with the active hardware mode. Reading the default here means the oracle and
	// the function under test always agree on the mode being measured.
	inline mpfr_rnd_t current_mpfr_rounding_mode()
	{
		return mpfr_get_default_rounding_mode();
	}

	// Set the active hardware rounding mode and the MPFR default rounding mode together so a
	// directed-rounding campaign measures the function under test and the oracle in the same
	// mode. Both are restored on scope exit.
	class ScopedMpfrRoundingMode
	{
	public:
		explicit ScopedMpfrRoundingMode(int fe_mode) : guard_(fe_mode), previous_(mpfr_get_default_rounding_mode())
		{
			if (guard_)
			{
				mpfr_set_default_rounding_mode(fe_to_mpfr_rounding(fe_mode));
			}
		}

		~ScopedMpfrRoundingMode()
		{
			mpfr_set_default_rounding_mode(previous_);
		}

		ScopedMpfrRoundingMode(const ScopedMpfrRoundingMode &)			   = delete;
		ScopedMpfrRoundingMode & operator=(const ScopedMpfrRoundingMode &) = delete;

		explicit operator bool() const
		{
			return static_cast<bool>(guard_);
		}

	private:
		ccm::test::ForceRoundingMode guard_;
		mpfr_rnd_t previous_;
	};

	template <typename T>
	inline bool oracle_match(T actual, T expected, std::uint64_t max_ulp, std::uint64_t & ulp_distance, std::string & notes)
	{
		const auto distance = ccm::test::ulp::classify_distance(actual, expected);
		ulp_distance		= distance.distance;

		if (std::isnan(expected))
		{
			if (!std::isnan(actual))
			{
				notes = "expected NaN from reference oracle";
				return false;
			}

			return true;
		}

		if (std::isinf(expected))
		{
			if (actual != expected)
			{
				notes = "infinity mismatch";
				return false;
			}

			return true;
		}

		if (actual == T{} && expected == T{})
		{
			if (std::signbit(actual) != std::signbit(expected))
			{
				notes = "signed-zero mismatch";
				return false;
			}

			return true;
		}

		if (distance.kind != ccm::test::ulp::relation::finite)
		{
			notes = "non-finite mismatch";
			return false;
		}

		if (distance.distance > max_ulp)
		{
			notes = "ULP threshold exceeded";
			return false;
		}

		return true;
	}

	template <typename T>
	inline bool exceptional_or_zero_match(T actual, T reference)
	{
		return same_value(actual, reference);
	}

	template <typename T>
	inline bool is_exceptional_or_zero_result(T value)
	{
		return std::isnan(value) || std::isinf(value) || value == T{};
	}

	template <typename T, typename ActualFn, typename ReferenceFn, typename IndependentFn, typename SkipFn>
	inline std::optional<failure_record<T>>
	evaluate_binary_mpfr_case(const pow_case<T> & test_case, std::string_view function_name, std::string_view path_name,
							  ccm::test::pow_path::validation_path path, ActualFn actual_fn, ReferenceFn reference_fn, IndependentFn independent_fn,
							  SkipFn skip_case, mpfr_prec_t oracle_precision, std::uint64_t max_ulp, run_summary<T> & summary, std::uint64_t target_ulp = 0,
							  std::uint64_t seed = 0, std::string_view search_mode = {}, std::vector<failure_record<T>> * event_log = nullptr)
	{
		if (skip_case(path, test_case.base, test_case.exponent))
		{
			++summary.skipped_count;
			return std::nullopt;
		}

		++summary.case_count;

		const mpfr_rnd_t rounding = current_mpfr_rounding_mode();
		const T actual			  = actual_fn(test_case.base, test_case.exponent);

		const T mpfr		   = reference_fn(test_case.base, test_case.exponent, oracle_precision, rounding);
		const auto independent = independent_fn(test_case.base, test_case.exponent);
		const auto vote		   = compare_references(function_name, actual, mpfr, independent, test_case.base, test_case.exponent, T{}, std::fegetround());

		summary.independent_source = independent.source;
		if (vote.agreement == Agreement::with_independent)
		{
			++summary.mpfr_policy_mismatch_count;
		}
		else if (vote.agreement == Agreement::with_mpfr)
		{
			++summary.oracle_corrected_count;
		}

		std::uint64_t distance = 0;
		std::string notes;
		bool pass = false;
		if (vote.expected)
		{
			pass = oracle_match(actual, *vote.expected, max_ulp, distance, notes);
			record_worst_case(summary, distance, test_case.base, test_case.exponent, actual, *vote.expected);
		}
		else
		{
			notes = "no majority, reported reference is MPFR";
		}

		if (pass)
		{
			if (distance > target_ulp)
			{
				++summary.above_target_count;
				if (event_log != nullptr)
				{
					event_log->push_back(make_failure_record(function_name,
															 path_name,
															 test_case.provenance,
															 test_case.base,
															 test_case.exponent,
															 actual,
															 *vote.expected,
															 distance,
															 current_rounding_mode_name(),
															 static_cast<unsigned long>(oracle_precision),
															 seed,
															 search_mode,
															 "above correctly-rounded target",
															 "mpfr_above_target"));
				}
			}

			return std::nullopt;
		}

		++summary.failure_count;
		auto record = make_failure_record(function_name,
										  path_name,
										  test_case.provenance,
										  test_case.base,
										  test_case.exponent,
										  actual,
										  vote.expected.value_or(mpfr),
										  distance,
										  current_rounding_mode_name(),
										  static_cast<unsigned long>(oracle_precision),
										  seed,
										  search_mode,
										  notes,
										  vote.expected ? "mpfr_hard_failure" : "no_majority");
		if (event_log != nullptr)
		{
			event_log->push_back(record);
		}

		return record;
	}

	template <typename T>
	struct ternary_case
	{
		T x;
		T y;
		T z;
		std::string provenance;
	};

	template <typename T>
	struct ternary_failure_record
	{
		std::string function_name;
		std::string input_type;
		std::string path;
		std::string provenance;
		T x;
		T y;
		T z;
		T actual;
		T expected;
		std::string x_bits;
		std::string y_bits;
		std::string z_bits;
		std::string actual_bits;
		std::string expected_bits;
		std::uint64_t ulp_distance = 0;
		std::string rounding_mode;
		unsigned long oracle_precision = 0;
		std::string compiler;
		std::string platform;
		std::string fma_enabled;
		std::string implementation;
		std::string configuration_name;
		std::string optimization_mode;
		std::uint64_t seed = 0;
		std::string timestamp;
		std::string notes;
		std::string event_kind;
	};

	template <typename T>
	struct ternary_run_summary
	{
		std::size_t case_count				   = 0;
		std::size_t failure_count			   = 0;
		std::size_t mpfr_policy_mismatch_count = 0;
		std::uint64_t max_observed_ulp		   = 0;
		T worst_x{};
		T worst_y{};
		T worst_z{};
		T worst_actual{};
		T worst_expected{};
	};

	template <typename T>
	inline void record_worst_ternary_case(ternary_run_summary<T> & summary, std::uint64_t ulp_distance, const ternary_case<T> & test_case, T actual, T expected)
	{
		if (ulp_distance >= summary.max_observed_ulp)
		{
			summary.max_observed_ulp = ulp_distance;
			summary.worst_x			 = test_case.x;
			summary.worst_y			 = test_case.y;
			summary.worst_z			 = test_case.z;
			summary.worst_actual	 = actual;
			summary.worst_expected	 = expected;
		}
	}

	template <typename T>
	inline ternary_failure_record<T> make_ternary_failure_record(std::string_view function_name, std::string_view path, std::string_view provenance, T x, T y,
																 T z, T actual, T expected, std::uint64_t ulp_distance, unsigned long oracle_precision,
																 std::uint64_t seed, std::string_view notes, std::string_view event_kind = "mpfr_hard_failure")
	{
		return ternary_failure_record<T>{
			std::string(function_name),
			scalar_type_name<T>(),
			std::string(path),
			std::string(provenance),
			x,
			y,
			z,
			actual,
			expected,
			bits_hex(x),
			bits_hex(y),
			bits_hex(z),
			bits_hex(actual),
			bits_hex(expected),
			ulp_distance,
			current_rounding_mode_name(),
			oracle_precision,
			compiler_id(),
			platform_id(),
			fma_status(),
			fma_implementation_name<T>(),
			fma_configuration_name(),
			optimization_mode(),
			seed,
			utc_timestamp(),
			std::string(notes),
			std::string(event_kind),
		};
	}

	template <typename T, typename ActualFn, typename ReferenceFn, typename IndependentFn>
	inline std::optional<ternary_failure_record<T>> evaluate_ternary_mpfr_case(const ternary_case<T> & test_case, std::string_view function_name,
																			   std::string_view path_name, ActualFn actual_fn, ReferenceFn reference_fn,
																			   IndependentFn independent_fn, mpfr_prec_t oracle_precision,
																			   std::uint64_t max_ulp, std::uint64_t seed, ternary_run_summary<T> & summary)
	{
		++summary.case_count;

		const mpfr_rnd_t rounding = current_mpfr_rounding_mode();
		const T actual			  = actual_fn(test_case.x, test_case.y, test_case.z);
		const T mpfr			  = reference_fn(test_case.x, test_case.y, test_case.z, oracle_precision, rounding);
		const auto independent	  = independent_fn(test_case.x, test_case.y, test_case.z);
		const auto vote			  = compare_references(function_name, actual, mpfr, independent, test_case.x, test_case.y, test_case.z, std::fegetround());
		if (vote.agreement == Agreement::with_independent)
		{
			++summary.mpfr_policy_mismatch_count;
		}

		std::uint64_t distance = 0;
		std::string notes;
		bool pass = false;
		if (vote.expected)
		{
			pass = oracle_match(actual, *vote.expected, max_ulp, distance, notes);
			record_worst_ternary_case(summary, distance, test_case, actual, *vote.expected);
		}
		else
		{
			notes = "no majority, reported reference is MPFR";
		}

		if (pass)
		{
			return std::nullopt;
		}

		++summary.failure_count;
		return make_ternary_failure_record(function_name,
										   path_name,
										   test_case.provenance,
										   test_case.x,
										   test_case.y,
										   test_case.z,
										   actual,
										   vote.expected.value_or(mpfr),
										   distance,
										   static_cast<unsigned long>(oracle_precision),
										   seed,
										   notes.empty() ? "ULP threshold exceeded" : notes,
										   vote.expected ? "mpfr_hard_failure" : "no_majority");
	}

	template <typename T>
	struct unary_case
	{
		T input;
		std::string provenance;
	};

	template <typename T>
	struct unary_failure_record
	{
		std::string function_name;
		std::string input_type;
		std::string path;
		std::string provenance;
		T input;
		T actual;
		T expected;
		std::string input_bits;
		std::string actual_bits;
		std::string expected_bits;
		std::uint64_t ulp_distance = 0;
		std::string rounding_mode;
		unsigned long oracle_precision = 0;
		std::string compiler;
		std::string platform;
		std::string fma_enabled;
		std::string configuration_name;
		std::string optimization_mode;
		std::uint64_t seed = 0;
		std::string timestamp;
		std::string notes;
		std::string event_kind;
	};

	template <typename T>
	struct unary_run_summary
	{
		std::string_view independent_source;
		std::size_t case_count				   = 0;
		std::size_t failure_count			   = 0;
		std::size_t mpfr_policy_mismatch_count = 0;
		std::size_t above_target_count		   = 0;
		std::uint64_t max_observed_ulp		   = 0;
		T worst_input{};
		T worst_actual{};
		T worst_expected{};
	};

	template <typename T>
	inline void record_worst_unary_case(unary_run_summary<T> & summary, std::uint64_t ulp_distance, const unary_case<T> & test_case, T actual, T expected)
	{
		if (ulp_distance >= summary.max_observed_ulp)
		{
			summary.max_observed_ulp = ulp_distance;
			summary.worst_input		 = test_case.input;
			summary.worst_actual	 = actual;
			summary.worst_expected	 = expected;
		}
	}

	template <typename T>
	inline unary_failure_record<T> make_unary_failure_record(std::string_view function_name, std::string_view path, std::string_view provenance, T input,
															 T actual, T expected, std::uint64_t ulp_distance, unsigned long oracle_precision,
															 std::uint64_t seed, std::string_view notes, std::string_view event_kind = "mpfr_hard_failure")
	{
		return unary_failure_record<T>{
			std::string(function_name),
			scalar_type_name<T>(),
			std::string(path),
			std::string(provenance),
			input,
			actual,
			expected,
			bits_hex(input),
			bits_hex(actual),
			bits_hex(expected),
			ulp_distance,
			current_rounding_mode_name(),
			oracle_precision,
			compiler_id(),
			platform_id(),
			fma_status(),
			pow_configuration_name(),
			optimization_mode(),
			seed,
			utc_timestamp(),
			std::string(notes),
			std::string(event_kind),
		};
	}

	template <typename T, typename ActualFn>
	inline std::optional<unary_failure_record<T>>
	evaluate_unary_mpfr_case(const unary_case<T> & test_case, std::string_view function_name, std::string_view path_name, ActualFn actual_fn,
							 mpfr_prec_t oracle_precision, std::uint64_t max_ulp, std::uint64_t seed, unary_run_summary<T> & summary,
							 std::uint64_t target_ulp = 0, std::vector<unary_failure_record<T>> * event_log = nullptr)
	{
		++summary.case_count;

		const int rounding		   = std::fegetround();
		const T actual			   = actual_fn(test_case.input);
		const T mpfr			   = mpfr_reference(function_name, test_case.input, T{}, T{}, rounding, 0, oracle_precision);
		const auto independent	   = independent_reference(function_name, test_case.input, T{}, T{}, rounding);
		summary.independent_source = independent.source;
		const auto vote			   = compare_references(function_name, actual, mpfr, independent, test_case.input, T{}, T{}, rounding);
		if (vote.agreement == Agreement::with_independent)
		{
			++summary.mpfr_policy_mismatch_count;
		}

		std::uint64_t distance = 0;
		std::string notes;
		bool pass = false;
		if (vote.expected)
		{
			pass = oracle_match(actual, *vote.expected, max_ulp, distance, notes);
			record_worst_unary_case(summary, distance, test_case, actual, *vote.expected);
		}
		else
		{
			notes = "no majority, reported reference is MPFR";
		}

		if (pass)
		{
			if (distance > target_ulp)
			{
				++summary.above_target_count;
				if (event_log != nullptr)
				{
					event_log->push_back(make_unary_failure_record(function_name,
																   path_name,
																   test_case.provenance,
																   test_case.input,
																   actual,
																   *vote.expected,
																   distance,
																   static_cast<unsigned long>(oracle_precision),
																   seed,
																   "above correctly-rounded target",
																   "mpfr_above_target"));
				}
			}

			return std::nullopt;
		}

		++summary.failure_count;
		auto record = make_unary_failure_record(function_name,
												path_name,
												test_case.provenance,
												test_case.input,
												actual,
												vote.expected.value_or(mpfr),
												distance,
												static_cast<unsigned long>(oracle_precision),
												seed,
												notes.empty() ? "ULP threshold exceeded" : notes,
												vote.expected ? "mpfr_hard_failure" : "no_majority");
		if (event_log != nullptr)
		{
			event_log->push_back(record);
		}

		return record;
	}
} // namespace ccm::test::oracle
