#include "kernels.hpp"

#ifdef CCM_BENCHMARK_COMPARISONS
	#include "mpfr_batch.hpp"
#endif

#include <cstdint>

namespace ccm::bench::standard
{
#include "kernel_table.inc"
}
