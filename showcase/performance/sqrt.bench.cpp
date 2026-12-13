#include "backends/libm_backend.hpp"
#include "bench/bench_common.hpp"

#include <benchmark/benchmark.h>

namespace
{
	using ccm::bench::external::Provider;
	using ccm::showcase::backends::register_libm;

	const auto * const glibc_libm = register_libm(Provider::glibc_libm, "sqrt");
	const auto * const llvm_libc  = register_libm(Provider::llvm_libc, "sqrt");

	static void BM_sqrt_ccmath_public(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_public::eval);
	}

	static void BM_sqrt_ccmath_generic(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_generic_gen::eval);
	}

	static void BM_sqrt_ccmath_rt(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_runtime_rt::eval);
	}

	// TODO: re-enable once the SSE2 and NEON layer exists.
	/*
	static void BM_sqrt_ccmath_simd(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_runtime_simd::eval);
	}
	*/
} // namespace

BENCHMARK(BM_sqrt_ccmath_public)->Name("sqrt/ccmath/public_default")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
BENCHMARK(BM_sqrt_ccmath_generic)->Name("sqrt/ccmath/generic_gen")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
BENCHMARK(BM_sqrt_ccmath_rt)->Name("sqrt/ccmath/runtime_rt")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
// TODO: re-enable once the SSE2 and NEON layer exists.
/*
BENCHMARK(BM_sqrt_ccmath_simd)->Name("sqrt/ccmath/runtime_simd")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
*/

BENCHMARK_MAIN();
