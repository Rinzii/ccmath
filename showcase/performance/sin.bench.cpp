#include "backends/libm_backend.hpp"
#include "bench/bench_common.hpp"

#include <benchmark/benchmark.h>

namespace
{
	using ccm::bench::external::Provider;
	using ccm::showcase::backends::register_libm;

	const auto * const glibc_libm = register_libm(Provider::glibc_libm, "sin");
	const auto * const llvm_libc  = register_libm(Provider::llvm_libc, "sin");

	static void BM_sin_ccmath_public(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_sin_public::eval);
	}

	static void BM_sin_ccmath_generic(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_sin_generic_gen::eval);
	}

	static void BM_sin_ccmath_rt(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_sin_runtime_rt::eval);
	}

	// TODO: re-enable once the SSE2 and NEON layer exists.
	/*
	static void BM_sin_ccmath_simd(benchmark::State & state)
	{
		ccm::showcase::bench::register_random_doubles(state, ccm::showcase::backends::ccmath_sin_runtime_simd::eval);
	}
	*/
} // namespace

BENCHMARK(BM_sin_ccmath_public)->Name("sin/ccmath/public_default")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
BENCHMARK(BM_sin_ccmath_generic)->Name("sin/ccmath/generic_gen")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
BENCHMARK(BM_sin_ccmath_rt)->Name("sin/ccmath/runtime_rt")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
// TODO: re-enable once the SSE2 and NEON layer exists.
/*
BENCHMARK(BM_sin_ccmath_simd)->Name("sin/ccmath/runtime_simd")->RangeMultiplier(2)->Range(8, 8 << 10)->Complexity();
*/

BENCHMARK_MAIN();
