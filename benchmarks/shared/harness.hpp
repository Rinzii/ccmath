#pragma once

#include "inputs.hpp"
#ifdef CCM_BENCHMARK_COMPARISONS
	#include "mpfr.hpp"
#endif

#include <benchmark/benchmark.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <tuple>
#include <type_traits>
#include <vector>

namespace ccm::bench
{
	inline constexpr std::int64_t kRangeMin = 8;
	inline constexpr std::int64_t kRangeMax = 8 << 10;

#ifdef CCM_BENCHMARK_COMPARISONS
	template <auto Function, bool PreserveType = false>
	struct MpfrOperation
	{};

	template <typename Plane>
	auto mpfr_operands(const Plane & values, mpfr_prec_t precision)
	{
		std::vector<MpfrValue> operands;
		operands.reserve(values.size());
		for (auto value : values)
		{
			operands.emplace_back(precision);
			set_mpfr(operands.back().get(), value);
		}
		return operands;
	}

	template <auto Function, bool PreserveType, typename First, typename... Others>
	void measure_mpfr(benchmark::State & state, MpfrOperation<Function, PreserveType>, const First & first, const Others &... others)
	{
		using Result			 = std::conditional_t<PreserveType, typename First::value_type, double>;
		constexpr auto precision = std::numeric_limits<Result>::digits;
		auto operands			 = std::make_tuple(mpfr_operands(first, precision), mpfr_operands(others, precision)...);
		MpfrRange range{std::numeric_limits<double>::min_exponent - std::numeric_limits<double>::digits + 1, std::numeric_limits<double>::max_exponent};
		MpfrValue output{precision};
		std::apply(
			[&](const auto &... plane)
			{
				for (auto _ : state)
				{
					for (std::size_t i = 0; i < first.size(); ++i)
					{
						int inexact = Function(output.get(), plane[i].get()..., MPFR_RNDN);
						if constexpr (std::is_floating_point_v<Result>)
						{
							mpfr_subnormalize(output.get(), inexact, MPFR_RNDN);
						}
						benchmark::DoNotOptimize(get_mpfr<Result>(output.get()));
					}
				}
			},
			operands);
		state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(first.size()));
	}

	template <auto Function, bool PreserveType, typename... Values>
	void measure_scalar(benchmark::State & state, MpfrOperation<Function, PreserveType> fn, Values... values)
	{
		measure_mpfr(state, fn, std::array<Values, 1>{values}...);
	}
#endif

	template <typename Fn, typename... Values>
	void measure_scalar(benchmark::State & state, Fn && fn, Values... values)
	{
		for (auto _ : state)
		{
			auto output = fn(static_cast<const volatile Values &>(values)...);
			benchmark::DoNotOptimize(output);
		}

		state.SetItemsProcessed(state.iterations());
	}

	template <typename T, typename Fn>
	void unary_fixed(benchmark::State & state, T value, Fn && fn)
	{
		measure_scalar(state, fn, value);
	}

	template <typename T, typename Fn>
	void binary_fixed(benchmark::State & state, T x, T y, Fn && fn)
	{
		measure_scalar(state, fn, x, y);
	}

	template <typename T, typename Fn>
	void ternary_fixed(benchmark::State & state, T x, T y, T z, Fn && fn)
	{
		measure_scalar(state, fn, x, y, z);
	}

	template <typename T, typename Fn>
	void unary_scalar(benchmark::State & state, Fn && fn)
	{
		measure_scalar(state, fn, static_cast<T>(state.range(0)));
		state.SetComplexityN(state.range(0));
	}

	template <typename T, typename Fn>
	void binary_scalar(benchmark::State & state, Fn && fn)
	{
		const auto x = static_cast<T>(state.range(0));
		measure_scalar(state, fn, x, x);
		state.SetComplexityN(state.range(0));
	}

	template <typename T, typename Fn>
	void ternary_scalar(benchmark::State & state, Fn && fn)
	{
		const auto x = static_cast<T>(state.range(0));
		measure_scalar(state, fn, x, x, x);
		state.SetComplexityN(state.range(0));
	}

	template <typename Fn, typename First, typename... Others>
	void measure_vector(benchmark::State & state, Fn && fn, First const & first, Others const &... others)
	{
		for (auto _ : state)
		{
			for (std::size_t i = 0; i < first.size(); ++i)
			{
				auto output = fn(first[i], others[i]...);
				benchmark::DoNotOptimize(output);
			}
		}

		const auto count = static_cast<std::int64_t>(first.size());
		state.SetItemsProcessed(state.iterations() * count);
		state.SetComplexityN(count);
	}

#ifdef CCM_BENCHMARK_COMPARISONS
	template <auto Function, bool PreserveType, typename First, typename... Others>
	void measure_vector(benchmark::State & state, MpfrOperation<Function, PreserveType> fn, const First & first, const Others &... others)
	{
		measure_mpfr(state, fn, first, others...);
		state.SetComplexityN(static_cast<std::int64_t>(first.size()));
	}
#endif

} // namespace ccm::bench
