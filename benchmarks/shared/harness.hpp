#pragma once

#include "inputs.hpp"

#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>

namespace ccm::bench
{
	inline constexpr std::int64_t kRangeMin = 8;
	inline constexpr std::int64_t kRangeMax = 8 << 10;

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
} // namespace ccm::bench
