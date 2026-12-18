#include "shared/paths.hpp"
#include "shared/register.hpp"

#include <ccmath/ccmath.hpp>

#include <cstdint>

int main(int argc, char ** argv)
{
	using namespace ccm::bench;
#if CCMATH_BENCH_HAS_CT
	const std::string name{"BM_basic_abs"};
	register_suite<1>(name + "_ccm",
					  [](auto x)
					  {
						  return ccm::abs(x);
					  });
	#ifdef CCM_BENCHMARK_COMPARISONS
	register_libms<double (*)(double)>(name,
									   "fabs",
									   [](const auto & variant, auto function)
									   {
										   register_random<double>(variant, function, std::make_index_sequence<1>{});
									   });
	register_libms<int (*)(int)>(name,
								 "abs",
								 [](const auto & variant, auto function)
								 {
									 register_random<int>(variant, function, std::make_index_sequence<1>{});
								 });
	const auto symbol = std::is_same_v<std::int64_t, int> ? "abs" : std::is_same_v<std::int64_t, long> ? "labs" : "llabs";
	register_libms(name, symbol, register_scalar<1, std::int64_t, std::int64_t (*)(std::int64_t)>);
	#endif
#endif
	return run_benchmarks(argc, argv);
}
