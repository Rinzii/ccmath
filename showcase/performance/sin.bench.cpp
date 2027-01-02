#include "backends/libm_backend.hpp"
#include "bench/bench_common.hpp"

#include <ccmath/math/trig/sin.hpp>
#if defined(CCMATH_SHOWCASE_HAS_GCEM)
	#include <gcem.hpp>
#endif

namespace
{
	using namespace ccm::showcase;
	const auto * const ccmath_public = compare("sin/ccmath/public_default",
											   [](double x)
											   {
												   return ccm::sin(x);
											   });
#if defined(CCMATH_SHOWCASE_HAS_GCEM)
	const auto * const gcem_public = compare("sin/gcem",
											 [](double x)
											 {
												 return gcem::sin(x);
											 });
#endif
	const auto * const glibc_libm = compare_library("sin/glibc_libm", "libm.so.6", "sin");
	const auto * const llvm_libc  = compare_library("sin/llvm_libc", llvm_library, "ccm_llvm_sin");
} // namespace

BENCHMARK_MAIN();
