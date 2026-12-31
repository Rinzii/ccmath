#include <ccmath/ext/clamp.hpp>

import ccmath.ext;
import ccmath.numbers;
import ccmath;

static_assert(ccm::ext::clamp(ccm::sqrt(4.0)) == 1.0);
static_assert(ccm::numbers::pi_v<float> > 3.14F);
static_assert(ccm::ext::align<int, 4, ccm::ext::AR::Direction::eUp>(5) == 8);
static_assert(ccm::ext::unsafe::repeat(5.0, 2.0) == 1.0);

template <typename T>
bool check_unaligned_batch()
{
	constexpr unsigned count = 48 / sizeof(T);
	alignas(32) T inputs[count + 2]{};
	alignas(32) T divisors[count + 2]{};
	alignas(32) T outputs[count + 2]{};
	alignas(32) int quotients[count + 2]{};

	for (unsigned i = 1; i <= count; ++i)
	{
		inputs[i]	= 9;
		divisors[i] = 5;
	}

	const auto matches = [&](T expected)
	{
		for (unsigned i = 1; i <= count; ++i)
		{
			if (outputs[i] != expected)
			{
				return false;
			}
		}

		return outputs[0] == 0 && outputs[count + 1] == 0;
	};

	ccm::ext::batch::sqrt(inputs + 1, outputs + 1, count);
	if (!matches(3))
	{
		return false;
	}

	ccm::ext::batch::remainder(inputs + 1, divisors + 1, outputs + 1, count);
	if (!matches(-1))
	{
		return false;
	}

	ccm::ext::batch::fmod(inputs + 1, divisors + 1, outputs + 1, count);
	if (!matches(4))
	{
		return false;
	}

	ccm::ext::batch::remquo(inputs + 1, divisors + 1, outputs + 1, quotients + 1, count);
	if (!matches(-1))
	{
		return false;
	}

	for (unsigned i = 1; i <= count; ++i)
	{
		if (quotients[i] != 2)
		{
			return false;
		}
	}

	return quotients[0] == 0 && quotients[count + 1] == 0;
}

bool check_extensions()
{
	volatile double x = 9.0;
	return ccm::sqrt(x) == 3.0 && check_unaligned_batch<float>() && check_unaligned_batch<double>();
}
