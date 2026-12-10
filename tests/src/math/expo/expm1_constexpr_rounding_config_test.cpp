#include "ccmath/math/expo/expm1.hpp"

int main()
{
	constexpr auto rounds_to = [](float input, float expected)
	{
		return ccm::expm1f(input) == expected && ccm::_internal::gen::expm1_gen(input) == expected;
	};

	constexpr int mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	static_assert(mode == CCM_FE_UPWARD || mode == CCM_FE_DOWNWARD);

	constexpr float next_above_minus_one = -0x1.fffffep-1F;
	constexpr float rounded				 = mode == CCM_FE_UPWARD ? next_above_minus_one : -1.0F;
	static_assert(rounds_to(-104.0F, rounded));
	static_assert(rounds_to(-0x1.154246p4F, rounded));
	static_assert(rounds_to(-0x1.154244p4F, rounded));
	static_assert(rounds_to(-17.0F, rounded));
	static_assert(rounds_to(-16.75F, rounded));
	static_assert(rounds_to(-0x1.0a2b24p4F, rounded));
	static_assert(rounds_to(-0x1.0a2b22p4F, mode == CCM_FE_UPWARD ? -0x1.fffffcp-1F : next_above_minus_one));
}
