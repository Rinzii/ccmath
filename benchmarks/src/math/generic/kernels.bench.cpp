// Built with CCM_CONFIG_DETERMINISTIC (see the benchmark module registry), so every ccm:: call
// below runs CCMath's generic kernels instead of lowering to the platform libm builtins.

#include "shared/inputs.hpp"

#include <benchmark/benchmark.h>

#include <ccmath/ccmath.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
	constexpr std::int64_t kInputCount = 256;

	// A fresh fixed-seed generator per benchmark keeps the inputs identical whatever subset runs.
	template <typename T>
	std::vector<T> uniform_inputs(double lo, double hi, std::uint_fast32_t seed)
	{
		ccm::bench::Randomizer rng{seed};
		std::vector<T> out;
		out.reserve(static_cast<std::size_t>(kInputCount));
		for (double v : rng.doubles(kInputCount, lo, hi))
		{
			out.push_back(static_cast<T>(v));
		}
		return out;
	}

	template <typename T, typename Fn>
	void unary_kernel(benchmark::State & state, double lo, double hi, Fn && fn)
	{
		auto const xs = uniform_inputs<T>(lo, hi, 937162211);
		for (auto _ : state)
		{
			for (T x : xs)
			{
				benchmark::DoNotOptimize(fn(x));
			}
		}
		state.SetItemsProcessed(state.iterations() * kInputCount);
	}

	template <typename T, typename Fn>
	void binary_kernel(benchmark::State & state, double x_lo, double x_hi, double y_lo, double y_hi, Fn && fn)
	{
		auto const xs = uniform_inputs<T>(x_lo, x_hi, 937162211);
		auto const ys = uniform_inputs<T>(y_lo, y_hi, 2654435761u);
		for (auto _ : state)
		{
			for (std::size_t i = 0; i < xs.size(); ++i)
			{
				benchmark::DoNotOptimize(fn(xs[i], ys[i]));
			}
		}
		state.SetItemsProcessed(state.iterations() * kInputCount);
	}
} // namespace

#define CCMATH_BENCH_KERNEL_UNARY_T(Name, T, Lo, Hi)                                                                                                           \
	static void BM_generic_##Name##_##T(benchmark::State & state)                                                                                              \
	{                                                                                                                                                          \
		unary_kernel<T>(state,                                                                                                                                 \
						Lo,                                                                                                                                    \
						Hi,                                                                                                                                    \
						[](T x)                                                                                                                                \
						{                                                                                                                                      \
							return ccm::Name(x);                                                                                                               \
						});                                                                                                                                    \
	}                                                                                                                                                          \
	BENCHMARK(BM_generic_##Name##_##T);

#define CCMATH_BENCH_KERNEL_BINARY_T(Name, T, XLo, XHi, YLo, YHi)                                                                                              \
	static void BM_generic_##Name##_##T(benchmark::State & state)                                                                                              \
	{                                                                                                                                                          \
		binary_kernel<T>(state,                                                                                                                                \
						 XLo,                                                                                                                                  \
						 XHi,                                                                                                                                  \
						 YLo,                                                                                                                                  \
						 YHi,                                                                                                                                  \
						 [](T x, T y)                                                                                                                          \
						 {                                                                                                                                     \
							 return ccm::Name(x, y);                                                                                                           \
						 });                                                                                                                                   \
	}                                                                                                                                                          \
	BENCHMARK(BM_generic_##Name##_##T);

#define CCMATH_BENCH_KERNEL_UNARY(Name, Lo, Hi)                                                                                                                \
	CCMATH_BENCH_KERNEL_UNARY_T(Name, double, Lo, Hi)                                                                                                          \
	CCMATH_BENCH_KERNEL_UNARY_T(Name, float, Lo, Hi)

#define CCMATH_BENCH_KERNEL_BINARY(Name, XLo, XHi, YLo, YHi)                                                                                                   \
	CCMATH_BENCH_KERNEL_BINARY_T(Name, double, XLo, XHi, YLo, YHi)                                                                                             \
	CCMATH_BENCH_KERNEL_BINARY_T(Name, float, XLo, XHi, YLo, YHi)

// Exponential
CCMATH_BENCH_KERNEL_UNARY(exp, -20.0, 20.0)
CCMATH_BENCH_KERNEL_UNARY(exp2, -30.0, 30.0)
CCMATH_BENCH_KERNEL_UNARY(expm1, -1.0, 1.0)
CCMATH_BENCH_KERNEL_UNARY(log, 1e-3, 1e3)
CCMATH_BENCH_KERNEL_UNARY(log2, 1e-3, 1e3)
CCMATH_BENCH_KERNEL_UNARY(log10, 1e-3, 1e3)
CCMATH_BENCH_KERNEL_UNARY(log1p, -0.5, 10.0)

// Power
CCMATH_BENCH_KERNEL_UNARY(sqrt, 0.0, 1e3)
CCMATH_BENCH_KERNEL_UNARY(cbrt, -1e3, 1e3)
CCMATH_BENCH_KERNEL_BINARY(pow, 0.1, 10.0, -5.0, 5.0)
CCMATH_BENCH_KERNEL_BINARY(hypot, -1e2, 1e2, -1e2, 1e2)

// Trigonometric
CCMATH_BENCH_KERNEL_UNARY(sin, -10.0, 10.0)
CCMATH_BENCH_KERNEL_UNARY(cos, -10.0, 10.0)
CCMATH_BENCH_KERNEL_UNARY(tan, -1.5, 1.5)
CCMATH_BENCH_KERNEL_UNARY(asin, -1.0, 1.0)
CCMATH_BENCH_KERNEL_UNARY(acos, -1.0, 1.0)
CCMATH_BENCH_KERNEL_UNARY(atan, -10.0, 10.0)
CCMATH_BENCH_KERNEL_BINARY(atan2, -10.0, 10.0, -10.0, 10.0)

BENCHMARK_MAIN();
