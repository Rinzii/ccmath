// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "ccmath/__internal/types/dyadic_float.hpp"

namespace
{
	using namespace ccm::_internal::types;
	using U = UInt<128>;

	constexpr int mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	constexpr U half   = U(1) << 127;

	constexpr bool check(Sign sign)
	{
		const bool away = mode == (sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
		const bool near = mode == CCM_FE_TONEAREST;
		return rounding_direction(U(1), 0, sign) == 0 && rounding_direction(U(4), 2, sign) == 0 && rounding_direction(U(1), 1, sign) == (away ? 1 : -1) &&
			   rounding_direction(U(3), 1, sign) == (away || near ? 1 : -1) && rounding_direction(U(5), 3, sign) == (away || near ? 1 : -1) &&
			   rounding_direction(half, 128, sign) == (away ? 1 : -1) && rounding_direction(half + U(1), 128, sign) == (away || near ? 1 : -1) &&
			   rounding_direction(half, 129, sign) == (away ? 1 : -1) && rounding_direction(U(0), 129, sign) == 0;
	}

	static_assert(check(Sign::POS) && check(Sign::NEG));

	constexpr bool check_round(Sign sign, std::size_t shift)
	{
		const auto rounded = DyadicFloat<128>::round(sign, 0, half, shift);
		const bool away	   = mode == (sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
		return rounded.sign == sign && rounded.exponent == (away ? -127 : 0) && rounded.mantissa == (away ? half : U(0));
	}

	static_assert(check_round(Sign::POS, 128) && check_round(Sign::NEG, 128));
	static_assert(check_round(Sign::POS, 129) && check_round(Sign::NEG, 129));
} // namespace
