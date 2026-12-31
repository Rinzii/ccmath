#include <ccmath/__internal/config/arch/cpu_features.hpp>
#include <ccmath/ext/batch.hpp>
#include <ccmath/math/basic/fma.hpp>
#include <ccmath/math/compare/signbit.hpp>

#include <cerrno>
#include <limits>

static unsigned queries{};

extern "C" unsigned long __wrap_getauxval(unsigned long type)
{
	if (type == AT_HWCAP)
	{
		++queries;
	}

	errno = ENOENT;
	return 0;
}

int main()
{
	errno = EDOM;
	const double inputs[]{4.0, std::numeric_limits<double>::denorm_min(), -0.0, 9.0};
	double roots[4]{};
	ccm::ext::batch::sqrt(inputs, roots, 4);
	if (errno != EDOM || ccm::_internal::rt::use_native_math())
	{
		return 1;
	}

	if (roots[0] != 2.0 || roots[1] != 0x1p-537 || !ccm::signbit(roots[2]) || roots[3] != 3.0)
	{
		return 2;
	}

	volatile double x = 1.0 + 0x1p-30;
	if (ccm::fma(x, 1.0 - 0x1p-30, -1.0) != -0x1p-60)
	{
		return 3;
	}

	return queries == 1 ? 0 : 4;
}
