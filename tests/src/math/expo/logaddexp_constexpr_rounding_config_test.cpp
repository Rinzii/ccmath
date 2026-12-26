#include "ccmath/math/expo/logaddexp.hpp"

int main()
{
	constexpr int mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	static_assert(mode == CCM_FE_UPWARD || mode == CCM_FE_DOWNWARD || mode == CCM_FE_TOWARDZERO);
	constexpr bool upward	= mode == CCM_FE_UPWARD;
	constexpr bool downward = mode == CCM_FE_DOWNWARD;

	static_assert(ccm::logaddexp(1.0F, -1000.0F) == (upward ? 0x1.000002p0F : 1.0F));
	static_assert(ccm::logaddexp(-1.0, -1000.0) == (downward ? -1.0 : -0x1.fffffffffffffp-1));
	static_assert(ccm::logaddexp(0, -40.0) == (upward ? 0x1.39792499b1a25p-58 : 0x1.39792499b1a24p-58));
	static_assert(ccm::logaddexp(-1.0, -2.0) == (downward ? -0x1.5f9c2a0209f6ep-1 : -0x1.5f9c2a0209f6dp-1));
	static_assert(ccm::logaddexp(-0x1.62e42fefa39efp-1, -0x1.62e42fefa39efp-1) == (upward ? 0x1.abc9e3b39804p-56 : 0x1.abc9e3b39803fp-56));
}
