#include "batch.hpp"

#if defined(CCM_POW_GENERIC) || defined(CCM_POW_PUBLIC)
	#include <ccmath/math/power/pow.hpp>
#elif defined(CCM_POW_GCEM) || defined(CCM_POW_GCEM_INTEGER)
	#include <gcem.hpp>
#elif defined(CCM_POW_BOOST)
	#include <boost/math/special_functions/pow.hpp>
#endif

#include <type_traits>

namespace ccm::bench::power::CCM_POW_NAMESPACE
{
	template <typename T, int Power>
	void batch(const T * __restrict bases, const T * __restrict exponents, T * __restrict output, std::size_t count)
	{
		for (std::size_t i = 0; i < count; ++i)
		{
			const T x				   = bases[i];
			[[maybe_unused]] const T y = Power == 0 ? exponents[i] : static_cast<T>(Power);
#if defined(CCM_POW_GENERIC)
			output[i] = ccm::_internal::gen::pow_gen(x, y);
#elif defined(CCM_POW_PUBLIC)
			output[i] = ccm::pow(x, y);
#elif defined(CCM_POW_GCEM)
			output[i] = gcem::pow(x, y);
#elif defined(CCM_POW_GCEM_INTEGER)
			static_assert(std::is_same_v<decltype(gcem::pow(x, Power)), T>);
			output[i] = gcem::pow(x, Power);
#elif defined(CCM_POW_BOOST)
			static_assert(std::is_same_v<decltype(boost::math::pow<Power>(x)), T>);
			output[i] = boost::math::pow<Power>(x);
#elif defined(CCM_POW_MULTIPLY)
			const T x2 = x * x;
			if constexpr (Power == 3)
			{
				output[i] = x2 * x;
			}
			else
			{
				static_assert(Power == 7);
				const T x4 = x2 * x2;
				output[i]  = (x4 * x2) * x;
			}
#elif defined(CCM_POW_ADD)
			output[i] = x + y;
#else
	#error "Select a scalar pow benchmark implementation"
#endif
		}
	}
} // namespace ccm::bench::power::CCM_POW_NAMESPACE

#include "batch_table.hpp"
