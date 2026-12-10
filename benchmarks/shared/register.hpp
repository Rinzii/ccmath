#pragma once

#include "harness.hpp"
#include "paths.hpp"

#ifdef CCM_BENCHMARK_COMPARISONS
	#include "external_libm.hpp"
#endif

#include <benchmark/benchmark.h>

#include <cstdint>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

#ifdef CODSPEED_ENABLED
	#define CCMATH_BENCH_NAME(name) (CUR_FILE + name)
#else
	#define CCMATH_BENCH_NAME(name)                                                                                                                            \
		std::string                                                                                                                                            \
		{                                                                                                                                                      \
			name                                                                                                                                               \
		}
#endif

namespace ccm::bench
{
#ifdef CCM_BENCHMARK_COMPARISONS
	template <typename Signature>
	void register_libms(const std::string & prefix, const char * symbol, void (*register_cases)(const std::string &, Signature))
	{
		for (auto provider : {external::Provider::openlibm, external::Provider::aocl})
		{
			const auto resolved = external::library(provider).resolve<Signature>(symbol);
			const auto name		= prefix + "_" + external::name(provider);
			if (resolved.function)
			{
				register_cases(name, resolved.function);
			}
			else
			{
				std::cerr << name << " (" << symbol << "): " << resolved.unavailable << '\n';
			}
		}
	}
#endif

	template <typename Fn>
	void register_range(const std::string & name, Fn fn)
	{
		benchmark::RegisterBenchmark(name.c_str(), fn)->RangeMultiplier(2)->Range(kRangeMin, kRangeMax)->Complexity()->UseRealTime();
	}

	template <std::size_t Arity, typename T, typename Fn>
	void register_scalar(const std::string & name, Fn fn)
	{
		static_assert(Arity >= 1 && Arity <= 3);
		const auto workload = [fn](benchmark::State & state)
		{
			if constexpr (Arity == 1)
			{
				unary_scalar<T>(state, fn);
			}
			else if constexpr (Arity == 2)
			{
				binary_scalar<T>(state, fn);
			}
			else
			{
				ternary_scalar<T>(state, fn);
			}
		};
		register_range(name + "_scalar", workload);
	}

	template <typename T>
	auto random_plane(std::int64_t count, std::size_t operand)
	{
		if constexpr (std::is_integral_v<T>)
		{
			return random_integers(count, operand);
		}
		else
		{
			return random_doubles(count, operand);
		}
	}

	template <typename T, typename Fn, std::size_t... Index>
	void register_random(const std::string & name, Fn fn, std::index_sequence<Index...>)
	{
		const auto workload = [fn](benchmark::State & state)
		{
			measure_vector(state, fn, random_plane<T>(state.range(0), Index)...);
		};
		register_range(name + (std::is_integral_v<T> ? "_rand_int" : "_rand_double"), workload);
	}

	template <std::size_t Arity, typename Fn>
	void register_suite(const std::string & name, Fn fn)
	{
		using Scalar = std::conditional_t<Arity == 1, std::int64_t, double>;
		register_scalar<Arity, Scalar>(name, fn);
		register_random<int>(name, fn, std::make_index_sequence<Arity>{});
		register_random<double>(name, fn, std::make_index_sequence<Arity>{});
	}

	inline int run_benchmarks(int argc, char ** argv)
	{
		benchmark::Initialize(&argc, argv);
		if (benchmark::ReportUnrecognizedArguments(argc, argv))
		{
			return 1;
		}
		benchmark::RunSpecifiedBenchmarks();
		benchmark::Shutdown();
		return 0;
	}
} // namespace ccm::bench
