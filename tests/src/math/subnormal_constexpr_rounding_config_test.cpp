#include "ccmath/math/compare/signbit.hpp"
#include "ccmath/math/expo/expm1.hpp"
#include "ccmath/math/expo/log1p.hpp"
#include "ccmath/math/trig/asin.hpp"
#include "ccmath/math/trig/sin.hpp"

#include <limits>

template <typename T>
void check_subnormal_rounding()
{
	constexpr auto matches = [](T actual, T expected)
	{
		return actual == expected && ccm::signbit(actual) == ccm::signbit(expected);
	};

	static_assert(matches(ccm::sin(-T{0}), -T{0}));
	static_assert(matches(ccm::asin(-T{0}), -T{0}));
	static_assert(matches(ccm::log1p(-T{0}), -T{0}));
	static_assert(matches(ccm::expm1(-T{0}), -T{0}));

#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	constexpr auto mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	constexpr auto unit = std::numeric_limits<T>::denorm_min();

	constexpr T positive_inward	 = mode == CCM_FE_DOWNWARD || mode == CCM_FE_TOWARDZERO ? T{0} : unit;
	constexpr T negative_inward	 = mode == CCM_FE_UPWARD || mode == CCM_FE_TOWARDZERO ? -T{0} : -unit;
	constexpr T positive_outward = mode == CCM_FE_UPWARD ? 2 * unit : unit;
	constexpr T negative_outward = mode == CCM_FE_DOWNWARD ? -2 * unit : -unit;

	static_assert(matches(ccm::sin(unit), positive_inward));
	static_assert(matches(ccm::sin(-unit), negative_inward));
	static_assert(matches(ccm::asin(unit), positive_outward));
	static_assert(matches(ccm::asin(-unit), negative_outward));
	static_assert(matches(ccm::log1p(unit), positive_inward));
	static_assert(matches(ccm::log1p(-unit), negative_outward));
	static_assert(matches(ccm::expm1(unit), positive_outward));
	static_assert(matches(ccm::expm1(-unit), negative_inward));
#endif
}

int main()
{
	check_subnormal_rounding<float>();
	check_subnormal_rounding<double>();
	check_subnormal_rounding<long double>();
}
