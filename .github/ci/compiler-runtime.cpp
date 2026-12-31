#include <ccmath/ccmath.hpp>

#include <iostream>

int main()
{
	double x, y, a, b, c;
	if (!(std::cin >> x >> y >> a >> b >> c))
	{
		return 1;
	}

	if (ccm::hypot(x, y) != 5.0)
	{
		return 2;
	}

	if (ccm::fma(a, b, c) != -1.0)
	{
		return 3;
	}

	if (ccm::sqrt(static_cast<long double>(y)) != 2.0L)
	{
		return 4;
	}

	if (ccm::fmod(static_cast<long double>(y), static_cast<long double>(x)) != 1.0L)
	{
		return 5;
	}

	return 0;
}
