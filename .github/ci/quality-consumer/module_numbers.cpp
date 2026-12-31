import ccmath;

#include <ccmath/math/numbers.hpp>

static_assert(ccm::sqrt(4.0) == 2.0);
static_assert(ccm::numbers::pi_v<float> > 3.14F);

const double * mixed_pi()
{
	return &ccm::numbers::pi;
}
