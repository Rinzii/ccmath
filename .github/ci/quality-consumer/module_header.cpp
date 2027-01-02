#include <ccmath/ccmath.hpp>
#include <ccmath/ext/align.hpp>
#include <ccmath/math/numbers.hpp>

static_assert(__cplusplus == 201703L);
static_assert(CCMATH_ABI_VERSION == 1);

double (*header_sqrt())(double)
{
	return &ccm::sqrt<double>;
}

const int * header_zero()
{
	return &ccm::fp_zero;
}

const double * header_pi()
{
	return &ccm::numbers::pi;
}

bool header_rounds_up(ccm::ext::AR::Direction direction)
{
	return direction == ccm::ext::AR::Direction::eUp;
}
