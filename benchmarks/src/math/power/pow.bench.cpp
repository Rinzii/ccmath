#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace
{
	constexpr std::size_t kPairs  = 1024;
	constexpr std::uint64_t kSeed = 0x9E3779B97F4A7C15ULL;

	using PowFn = double (*)(double, double);

	double pow_std(double x, double y)
	{
		return std::pow(x, y);
	}

	// The public overload can call a builtin.
	double pow_ccm(double x, double y)
	{
		return ccm::pow(x, y);
	}

	double pow_gen(double x, double y)
	{
		return ccm::_internal::gen::pow_gen<double>(x, y);
	}

	// Map the engine output directly so the sample does not depend on the standard library.
	struct Rng
	{
		std::mt19937_64 gen{kSeed};

		double unit()
		{
			// Vigna's 53-bit conversion: https://prng.di.unimi.it/#doubles
			return static_cast<double>(gen() >> 11) * 0x1.0p-53;
		}

		double uniform(double lo, double hi)
		{
			return lo + (hi - lo) * unit();
		}

		int integer(int lo, int hi)
		{
			return lo + static_cast<int>(gen() % static_cast<std::uint64_t>(hi - lo + 1));
		}
	};

	void draw_general(Rng & rng, double & x, double & y)
	{
		x = std::exp2(rng.uniform(-8.0, 8.0));
		y = rng.uniform(-12.0, 12.0);
	}

	void draw_unit(Rng & rng, double & x, double & y)
	{
		x = rng.uniform(0x1.0p-20, 1.0);
		y = rng.unit();
	}

	void draw_gamma(Rng & rng, double & x, double & y)
	{
		x = rng.uniform(0x1.0p-10, 1.0);
		y = 2.2;
	}

	void draw_wide_base(Rng & rng, double & x, double & y)
	{
		x = std::exp2(rng.uniform(-100.0, 100.0));
		y = rng.uniform(-3.0, 3.0);
	}

	void draw_compound(Rng & rng, double & x, double & y)
	{
		x = rng.uniform(1.0, 1.1);
		y = rng.uniform(1.0, 400.0);
	}

	// These exponents exceed the cutoff for the rounding test.
	void draw_compound_long(Rng & rng, double & x, double & y)
	{
		x = rng.uniform(1.0, 1.001);
		y = rng.uniform(700.0, 5000.0);
	}

	void draw_integer(Rng & rng, double & x, double & y)
	{
		x			= std::exp2(rng.uniform(-4.0, 4.0));
		const int k = rng.integer(-8, 7);
		y			= static_cast<double>(k >= 0 ? k + 1 : k);
	}

	void draw_sqrt(Rng & rng, double & x, double & y)
	{
		x = std::exp2(rng.uniform(-8.0, 8.0));
		y = 0.5;
	}

	void draw_half_integer(Rng & rng, double & x, double & y)
	{
		x			   = std::exp2(rng.uniform(-4.0, 4.0));
		const double h = static_cast<double>(rng.integer(1, 7)) + 0.5;
		y			   = (rng.gen() & 1U) != 0U ? h : -h;
	}

	void run(benchmark::State & state, void (*draw)(Rng &, double &, double &), PowFn fn)
	{
		Rng rng;
		std::vector<double> xs(kPairs);
		std::vector<double> ys(kPairs);
		for (std::size_t i = 0; i < kPairs; ++i)
		{
			draw(rng, xs[i], ys[i]);
		}

		// Keep the indirect call in every measurement so none of the implementations gets inlined.
		benchmark::DoNotOptimize(fn);
		for (auto _ : state)
		{
			for (std::size_t i = 0; i < kPairs; ++i)
			{
				benchmark::DoNotOptimize(fn(xs[i], ys[i]));
			}
		}

		state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * static_cast<std::int64_t>(kPairs));

		// The inverse rate gives time per call rather than per batch. See https://github.com/google/benchmark/blob/main/docs/user_guide.md
		state.counters["per_call"] =
			benchmark::Counter(static_cast<double>(kPairs), benchmark::Counter::kIsIterationInvariantRate | benchmark::Counter::kInvert);
	}
} // namespace

#define CCMATH_BENCH_POW_WORKLOAD(Workload)                                                                                                                    \
	static void BM_power_pow_std_##Workload(benchmark::State & state)                                                                                          \
	{                                                                                                                                                          \
		run(state, draw_##Workload, pow_std);                                                                                                                  \
	}                                                                                                                                                          \
	static void BM_power_pow_ccm_##Workload(benchmark::State & state)                                                                                          \
	{                                                                                                                                                          \
		run(state, draw_##Workload, pow_ccm);                                                                                                                  \
	}                                                                                                                                                          \
	static void BM_power_pow_gen_##Workload(benchmark::State & state)                                                                                          \
	{                                                                                                                                                          \
		run(state, draw_##Workload, pow_gen);                                                                                                                  \
	}                                                                                                                                                          \
	BENCHMARK(BM_power_pow_std_##Workload);                                                                                                                    \
	BENCHMARK(BM_power_pow_ccm_##Workload);                                                                                                                    \
	BENCHMARK(BM_power_pow_gen_##Workload);

CCMATH_BENCH_POW_WORKLOAD(general)
CCMATH_BENCH_POW_WORKLOAD(unit)
CCMATH_BENCH_POW_WORKLOAD(gamma)
CCMATH_BENCH_POW_WORKLOAD(wide_base)
CCMATH_BENCH_POW_WORKLOAD(compound)
CCMATH_BENCH_POW_WORKLOAD(compound_long)
CCMATH_BENCH_POW_WORKLOAD(integer)
CCMATH_BENCH_POW_WORKLOAD(sqrt)
CCMATH_BENCH_POW_WORKLOAD(half_integer)

BENCHMARK_MAIN();
