#include "mathlib/ccmath.hpp"
#include "mathlib/ext/clamp.hpp"
#include "mathlib/math/numbers.hpp"
#include "mathlib/math/power/pow.hpp"
#include "mathlib/version.hpp"

static_assert(CCMATH_VERSION == CCMATH_TO_VERSION(CCMATH_VERSION_MAJOR, CCMATH_VERSION_MINOR, CCMATH_VERSION_PATCH));
static_assert(ccm::pow(2.0, 3.0) == 8.0);
static_assert(ccm::ext::clamp(ccm::numbers::pi) == 1.0);

int main()
{
	volatile double x = 9.0;
	return ccm::sqrt(x) == 3.0 ? 0 : 1;
}
