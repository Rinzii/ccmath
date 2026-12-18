#include "shared/paths.hpp"
#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

#if defined(CCM_BENCHMARK_COMPARISONS) && defined(CCM_BENCH_HAS_BOOST)
	#include <boost/math/special_functions/trunc.hpp>
#endif

int main(int argc, char ** argv)
{
	using namespace ccm::bench;
#if CCMATH_BENCH_HAS_CT
	const std::string name{"BM_nearest_trunc"};
	register_suite<1>(name + "_ccm",
					  [](auto x)
					  {
						  return ccm::trunc(x);
					  });
	#ifdef CCM_BENCHMARK_COMPARISONS
		#ifdef CCM_BENCH_HAS_BOOST
	register_suite<1>(name + "_boost_math",
					  [](auto x)
					  {
						  return boost::math::trunc(x);
					  });
		#endif
	register_libms(name, "trunc", register_suite<1, double (*)(double)>);
	#endif
#endif
	return run_benchmarks(argc, argv);
}
