#include <ccmath/ext/align.hpp>
#include <ccmath/math/numbers.hpp>
#include <ccmath/math/power/pow.hpp>
#include <ccmath/math/power/sqrt.hpp>

double (*header_root())(double)
{
	return &ccm::sqrt<double>;
}

double (*header_power())(float, int)
{
	return &ccm::pow<float, int>;
}

const double * header_pi()
{
	return &ccm::numbers::pi;
}

bool rounds_up(ccm::ext::AR::Direction direction)
{
	return direction == ccm::ext::AR::Direction::eUp;
}
