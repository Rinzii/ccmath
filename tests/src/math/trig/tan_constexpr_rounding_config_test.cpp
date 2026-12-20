#include "ccmath/math/trig/tan.hpp"

#include <limits>

int main()
{
	constexpr auto rounds_to = [](auto input, auto expected)
	{
		return ccm::tan(input) == expected && ccm::_internal::gen::tan_gen(input) == expected;
	};

	constexpr int mode	= ccm::_internal::support::fenv::constant_eval_rounding_mode();
	constexpr bool up	= mode == CCM_FE_UPWARD;
	constexpr bool down = mode == CCM_FE_DOWNWARD;
	static_assert(up || down || mode == CCM_FE_TOWARDZERO);

	static_assert(rounds_to(1.0, up ? 0x1.8eb245cbee3a6p+0 : 0x1.8eb245cbee3a5p+0));
	static_assert(rounds_to(-1.0, down ? -0x1.8eb245cbee3a6p+0 : -0x1.8eb245cbee3a5p+0));
	static_assert(rounds_to(1.0F, up ? 0x1.8eb246p+0F : 0x1.8eb244p+0F));
	static_assert(rounds_to(-1.0F, down ? -0x1.8eb246p+0F : -0x1.8eb244p+0F));
	static_assert(rounds_to(0x1.dfffffffffc7cp-21, up ? 0x1.e000000000546p-21 : 0x1.e000000000545p-21));
	static_assert(rounds_to(0x1p-27, up ? 0x1.0000000000001p-27 : 0x1p-27));
	static_assert(rounds_to(-0x1p-13F, down ? -0x1.000002p-13F : -0x1p-13F));
	static_assert(rounds_to(0x1.0088bcp+52F, up ? 0x1.ca1ed2p+0F : 0x1.ca1edp+0F));
	static_assert(rounds_to(-0x1.0088bcp+52F, down ? -0x1.ca1ed2p+0F : -0x1.ca1edp+0F));

#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	constexpr double tiny  = std::numeric_limits<double>::denorm_min();
	constexpr float tiny_f = std::numeric_limits<float>::denorm_min();
	static_assert(rounds_to(tiny, up ? 2 * tiny : tiny));
	static_assert(rounds_to(-tiny, down ? -2 * tiny : -tiny));
	static_assert(rounds_to(tiny_f, up ? 2 * tiny_f : tiny_f));
	static_assert(rounds_to(-tiny_f, down ? -2 * tiny_f : -tiny_f));
#endif
}
