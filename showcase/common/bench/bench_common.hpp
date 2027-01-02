#pragma once

#include <benchmark/benchmark.h>

#include <cstddef>
#include <random>
#include <string>
#include <vector>

namespace ccm::showcase
{
	using unary_function = double (*)(double);

	inline auto * compare(const std::string & label, unary_function operation)
	{
		return benchmark::RegisterBenchmark(label,
											[operation](benchmark::State & state)
											{
												std::mt19937 random{937162211U};
												std::uniform_real_distribution<double> sample(0.0, 1.0);
												std::vector<double> inputs(static_cast<std::size_t>(state.range(0)));

												for (auto & x : inputs)
												{
													x = sample(random);
												}

												for ([[maybe_unused]] auto _ : state)
												{
													for (double x : inputs)
													{
														benchmark::DoNotOptimize(operation(x));
													}
												}

												state.SetItemsProcessed(state.iterations() * state.range(0));
												state.SetComplexityN(state.range(0));
											})
			->RangeMultiplier(2)
			->Range(8, 8 << 10)
			->Complexity();
	}
} // namespace ccm::showcase
