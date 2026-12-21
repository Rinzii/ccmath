#include "backends/libm_backend.hpp"
#include "bench/bench_common.hpp"

#include <ccmath/math/power/sqrt.hpp>
#if defined(CCMATH_SHOWCASE_HAS_GCEM)
	#include <gcem.hpp>
#endif

namespace
{
	using namespace ccm::showcase;
	const auto * const ccmath_public = compare("sqrt/ccmath/public_default",
											   [](double x)
											   {
												   return ccm::sqrt(x);
											   });
#if defined(CCMATH_SHOWCASE_HAS_GCEM)
	const auto * const gcem_public = compare("sqrt/gcem",
											 [](double x)
											 {
												 return gcem::sqrt(x);
											 });
#endif
	const auto * const glibc_libm = compare_library("sqrt/glibc_libm", "libm.so.6", "sqrt");
	const auto * const llvm_libc  = compare_library("sqrt/llvm_libc", llvm_library, "ccm_llvm_sqrt");
} // namespace

BENCHMARK_MAIN();
