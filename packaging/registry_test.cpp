#include <ccmath/ccmath.hpp>
#include <ccmath/version.hpp>

#ifndef CCM_CONFIG_USE_RT_SIMD
	#error Expected the default CCMath runtime SIMD configuration
#endif

static_assert(CCMATH_VERSION == EXPECTED_CCMATH_VERSION);
static_assert(ccm::sqrt(25.0) == 5.0);

int main()
{
	volatile double side = 3.0;
	return ccm::hypot(side, 4.0) == 5.0 ? 0 : 1;
}
