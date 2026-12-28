#include <ccmath/ccmath.hpp>

double (*header_sqrt())(double)
{
	return &ccm::sqrt<double>;
}

const int * header_zero()
{
	return &ccm::fp_zero;
}
