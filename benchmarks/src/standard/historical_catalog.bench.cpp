#include "registration.hpp"

#ifdef CODSPEED_ENABLED
	#error Historical PR descriptors require native Google Benchmark.
#endif

namespace ccm::bench::standard
{
	extern const FamilyRegistration historical_catalog_benchmarks{
		"",
		[](const std::string & name, const Row & row)
		{
			benchmark::RegisterBenchmark(name, measure, row)->UseRealTime()->Unit(benchmark::kNanosecond);
		}};
} // namespace ccm::bench::standard
