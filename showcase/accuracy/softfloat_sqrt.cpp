#include "accuracy/unary_mpfr_runner.hpp"

// SoftFloat exports C symbols.
extern "C" {
#include <softfloat.h>
}

namespace ccm::showcase::accuracy
{
	bits softfloat_sqrt(bits input) noexcept
	{
		return f64_sqrt(float64_t{input}).v;
	}
} // namespace ccm::showcase::accuracy
