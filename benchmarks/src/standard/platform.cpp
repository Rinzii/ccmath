#include <cfloat>
#include <climits>
#include <cmath>
#include <iostream>

int main()
{
	std::cout << "{\"ld_digits\":" << LDBL_MANT_DIG << ",\"ld_width\":" << sizeof(long double) << ",\"long_width\":" << sizeof(long)
			  << ",\"fp_constants\":{\"FP_ILOGB0\":" << FP_ILOGB0 << ",\"FP_ILOGBNAN\":" << FP_ILOGBNAN << ",\"INT_MAX\":" << INT_MAX
			  << ",\"FP_NAN\":" << FP_NAN << ",\"FP_INFINITE\":" << FP_INFINITE << ",\"FP_ZERO\":" << FP_ZERO << ",\"FP_SUBNORMAL\":" << FP_SUBNORMAL
			  << ",\"FP_NORMAL\":" << FP_NORMAL << "}}";
}
