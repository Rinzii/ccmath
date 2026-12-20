#include "ccmath/math/power/sqrt.hpp"

#include <limits>

int main()
{
	constexpr int mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	static_assert(mode == CCM_FE_UPWARD || mode == CCM_FE_DOWNWARD || mode == CCM_FE_TOWARDZERO);
	constexpr bool upward = mode == CCM_FE_UPWARD;

	static_assert(ccm::sqrtf(0x1.000004p0F) == (upward ? 0x1.000002p0F : 1.0F));
	static_assert(ccm::sqrt(0x1.0000008p0) == (upward ? 0x1.0000004p0 : 0x1.0000003ffffffp0));
	static_assert(ccm::sqrtf(0x1.fffffep1F) == (upward ? 2.0F : 0x1.fffffep0F));
	static_assert(ccm::sqrt(0x1.fffffffffffffp1) == (upward ? 2.0 : 0x1.fffffffffffffp0));

	constexpr auto epsilon = std::numeric_limits<long double>::epsilon();
	static_assert(ccm::sqrtl(4.0L - 2 * epsilon) == (upward ? 2.0L : 2.0L - epsilon));
}
