#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

int main(int argc, char ** argv)
{
	using namespace ccm::bench;
#if CCMATH_BENCH_HAS_CT
	const auto name = CCMATH_BENCH_NAME("BM_basic_fdim");
	register_suite<2>(name + "_ccm",
					  [](auto x, auto y)
					  {
						  return ccm::fdim(x, y);
					  });
	#ifdef CCM_BENCHMARK_COMPARISONS
	register_suite<2>(name + "_mpfr", MpfrOperation<mpfr_dim>{});
	register_libms(name, "fdim", register_suite<2, double (*)(double, double)>);
	#endif
#endif
	return run_benchmarks(argc, argv);
}
