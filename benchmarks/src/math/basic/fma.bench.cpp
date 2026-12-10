#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

int main(int argc, char ** argv)
{
	using namespace ccm::bench;
#if CCMATH_BENCH_HAS_CT
	const auto name = CCMATH_BENCH_NAME("BM_basic_fma");
	register_suite<3>(name + "_ccm",
					  [](double x, double y, double z)
					  {
						  return ccm::fma(x, y, z);
					  });
	#ifdef CCM_BENCHMARK_COMPARISONS
	register_suite<3>(name + "_mpfr", MpfrOperation<mpfr_fma>{});
	register_libms(name, "fma", register_suite<3, double (*)(double, double, double)>);
	#endif
#endif
	return run_benchmarks(argc, argv);
}
