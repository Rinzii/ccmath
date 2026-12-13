#pragma once

#include "bench/bench_common.hpp"
#include "shared/external_libm.hpp"

#include <benchmark/benchmark.h>

#include <string>

namespace ccm::showcase::backends
{
	inline auto * register_libm(ccm::bench::external::Provider provider, const char * symbol)
	{
		const auto label   = std::string{symbol} + "/" + ccm::bench::external::name(provider);
		const auto binding = ccm::bench::external::library(provider).resolve<double (*)(double)>(symbol);

		if (binding.function == nullptr)
		{
			return benchmark::RegisterBenchmark(label,
												[reason = binding.unavailable](benchmark::State & state)
												{
													state.SkipWithMessage(reason);
												});
		}

		return benchmark::RegisterBenchmark(label, ccm::showcase::bench::register_random_doubles<double (*)(double)>, binding.function)
			->RangeMultiplier(2)
			->Range(8, 8 << 10)
			->Complexity();
	}
} // namespace ccm::showcase::backends
