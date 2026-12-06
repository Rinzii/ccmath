#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

#if defined(CCM_BENCHMARK_COMPARISONS) && defined(CCM_BENCH_HAS_GCEM)
	#include <gcem.hpp>
#endif

namespace
{
	template <typename Fn>
	void register_sqrt(const std::string & name, Fn fn)
	{
		ccm::bench::register_suite<1>(name, fn);
		const auto positive_finite = [fn](benchmark::State & state)
		{
			ccm::bench::measure_scalar(state, fn, 4.0);
		};
		benchmark::RegisterBenchmark((name + "_positive_finite_general").c_str(), positive_finite)->UseRealTime();
	}
} // namespace

int main(int argc, char ** argv)
{
	using namespace ccm::bench;
#if CCMATH_BENCH_HAS_CT || CCMATH_BENCH_HAS_RT
	const auto name = CCMATH_BENCH_NAME("BM_power_sqrt");
	register_sqrt(name + "_ccm",
				  [](double x)
				  {
					  return ccm::sqrt(x);
				  });
	#if CCMATH_BENCH_HAS_CT
	register_sqrt(name + "_gen",
				  [](double x)
				  {
					  return ccm::_internal::gen::sqrt_gen(x);
				  });
	#endif
	#ifdef CCM_BENCHMARK_COMPARISONS
		#ifdef CCM_BENCH_HAS_GCEM
	register_sqrt(name + "_gcem",
				  [](auto x)
				  {
					  return gcem::sqrt(static_cast<double>(x));
				  });
		#endif
	register_sqrt(name + "_mpfr", MpfrOperation<mpfr_sqrt>{});
	register_libms(name, "sqrt", register_sqrt<double (*)(double)>);
	#endif
#endif
	return run_benchmarks(argc, argv);
}
