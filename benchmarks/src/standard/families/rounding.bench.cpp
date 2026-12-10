#include "registration.hpp"

namespace ccm::bench::standard
{
	extern const FamilyRegistration nearest_benchmarks{CCM_STANDARD_SOURCE,
													   [](const std::string & name, const Row & row)
													   {
														   benchmark::RegisterBenchmark(name, measure, row)->UseRealTime()->Unit(benchmark::kNanosecond);
													   }};
} // namespace ccm::bench::standard
