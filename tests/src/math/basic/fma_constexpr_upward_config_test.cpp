/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <ccmath/__internal/support/bit_cast.hpp>
#include <ccmath/__internal/types/double_double.hpp>
#include <ccmath/ccmath.hpp>

#include <cstdint> // IWYU pragma: keep
#include <limits>

namespace
{
	constexpr float kUpwardSensitive = ccm::fmaf(0x1.fffep-1F, 0x1.fffep-1F, -0x1.ep-2F);

	static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(kUpwardSensitive) == ccm::_internal::support::bit_cast<std::uint32_t>(0x1.0ffc02p-1F),
				  "CCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD must affect constexpr ccm::fmaf");

	// The exact value is just below the midpoint: upward gives 1 and nearest gives 1 - 2^-53.
	constexpr double kExactFmaUpwardSensitive = ccm::_internal::types::exact_fma(1.0 + 0x1.0p-27, 1.0 - 0x1.0p-27, -0x1.0p-150);

	static_assert(ccm::_internal::support::bit_cast<std::uint64_t>(kExactFmaUpwardSensitive) == ccm::_internal::support::bit_cast<std::uint64_t>(1.0),
				  "CCM_CONSTEXPR_ROUNDING_MODE=FE_UPWARD must keep constexpr exact_fma on the software FMA");

	constexpr long double kSmallAngle	 = 0x1p-80L;
	constexpr long double kPreviousAngle = kSmallAngle - kSmallAngle * std::numeric_limits<long double>::epsilon() / 2;
	static_assert(ccm::atanl(-kSmallAngle) == -kPreviousAngle);
	static_assert(ccm::atan2l(-kSmallAngle, 1.0L) == -kPreviousAngle);
	static_assert(ccm::nextdownl(kSmallAngle) == kPreviousAngle);
	static_assert(ccm::nextupl(kPreviousAngle) == kSmallAngle);

	static_assert(ccm::atanl(std::numeric_limits<long double>::min()) == std::numeric_limits<long double>::min());

#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	using Limits = std::numeric_limits<long double>;
	static_assert(ccm::atan2l(-Limits::min(), 0.75L / Limits::epsilon()) == -Limits::denorm_min());
	static_assert(ccm::atan2l(Limits::min(), 0.75L / Limits::epsilon()) == 2 * Limits::denorm_min());
	static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(ccm::atanf(-std::numeric_limits<float>::denorm_min())) == 0x80000000U);
	static_assert(ccm::_internal::support::bit_cast<std::uint64_t>(ccm::atan(-std::numeric_limits<double>::denorm_min())) == 0x8000000000000000ULL);
	static_assert(ccm::atanl(-std::numeric_limits<long double>::min()) ==
				  std::numeric_limits<long double>::denorm_min() - std::numeric_limits<long double>::min());
#endif
} // namespace

int main()
{
	return 0;
}
