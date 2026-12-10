#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

#if defined(CCM_BENCHMARK_COMPARISONS) && defined(CCM_BENCH_HAS_GCEM)
	#include <gcem.hpp>
#endif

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

	// The public overload can call a builtin.
	double pow_ccm(double x, double y)
	{
		return ccm::pow(x, y);
	}

	double pow_gen(double x, double y)
	{
		return ccm::_internal::gen::pow_gen<double>(x, y);
	}

	// Map engine bits directly for reproducible samples across standard libraries.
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

	using Draw = void (*)(Rng &, double &, double &);

	void measure(benchmark::State & state, PowFn fn, const std::vector<double> & xs, const std::vector<double> & ys)
	{
		// An indirect call keeps inlining from favoring one implementation.
		PowFn volatile selected = fn;
		const auto function		= selected;
		for (auto _ : state)
		{
			for (std::size_t i = 0; i < kPairs; ++i)
			{
				benchmark::DoNotOptimize(function(xs[i], ys[i]));
			}
		}
		state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(kPairs));
	}

#ifdef CCM_BENCHMARK_COMPARISONS
	void measure(benchmark::State & state, ccm::bench::MpfrOperation<mpfr_pow> fn, const std::vector<double> & xs, const std::vector<double> & ys)
	{
		ccm::bench::measure_mpfr(state, fn, xs, ys);
	}
#endif

	template <typename Fn>
	void run(benchmark::State & state, Draw draw, Fn fn)
	{
		Rng rng;
		std::vector<double> xs(kPairs);
		std::vector<double> ys(kPairs);
		for (std::size_t i = 0; i < kPairs; ++i)
		{
			draw(rng, xs[i], ys[i]);
		}

		measure(state, fn, xs, ys);
		// The inverse rate gives time per call rather than per batch. See https://github.com/google/benchmark/blob/main/docs/user_guide.md
		state.counters["per_call"] =
			benchmark::Counter(static_cast<double>(kPairs), benchmark::Counter::kIsIterationInvariantRate | benchmark::Counter::kInvert);
	}

	template <typename Fn>
	void register_pow(const std::string & variant, Fn fn)
	{
		constexpr std::pair<const char *, Draw> workloads[] = {{"general", draw_general},
															   {"unit", draw_unit},
															   {"gamma", draw_gamma},
															   {"wide_base", draw_wide_base},
															   {"compound", draw_compound},
															   {"compound_long", draw_compound_long},
															   {"integer", draw_integer},
															   {"sqrt", draw_sqrt},
															   {"half_integer", draw_half_integer}};
		for (const auto & workload : workloads)
		{
			benchmark::RegisterBenchmark((variant + "_" + workload.first).c_str(), run<Fn>, workload.second, fn);
		}
	}
} // namespace

int main(int argc, char ** argv)
{
	using namespace ccm::bench;
	const auto name = CCMATH_BENCH_NAME("BM_power_pow");
	register_pow(name + "_ccm", pow_ccm);
	register_pow(name + "_gen", pow_gen);
#ifdef CCM_BENCHMARK_COMPARISONS
	#ifdef CCM_BENCH_HAS_GCEM
	register_pow(name + "_gcem", static_cast<PowFn>(gcem::pow<double, double>));
	#endif
	register_pow(name + "_mpfr", MpfrOperation<mpfr_pow>{});
	register_libms(name, "pow", register_pow<PowFn>);
#endif
	return run_benchmarks(argc, argv);
}
