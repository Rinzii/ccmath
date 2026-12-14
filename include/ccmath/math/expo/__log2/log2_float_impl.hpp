/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../../__internal/predef/unlikely.hpp" // IWYU pragma: keep
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp" // IWYU pragma: keep
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/types/fp_types.hpp"
#include "log2_data.hpp"

#include <cstdint>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{
		inline constexpr auto internalLog2DataFlt	 = _internal::log2_data<float>();
		inline constexpr auto & log2_tab_values_flt	 = _internal::log2_data<float>::tab;
		inline constexpr auto & log2_poly_values_flt = internalLog2DataFlt.poly;
		constexpr auto k_log2TableN_flt				 = (1 << _internal::k_log2TableBitsFlt);
		constexpr auto k_log2TableOff_flt			 = 0x3f330000;

		constexpr float log2_float_impl(float x)
		{
			using Bits				  = support::fp::FPBits<float>;
			constexpr auto min_normal = Bits::min_normal().uintval();
			auto intX				  = support::bit_cast<std::uint32_t>(x);

			// log2(1) handled in public log2(). Keep impl path consistent for direct calls.
			if (CCM_UNLIKELY(intX == 0x3f800000))
			{
				return 0.0F;
			}

			if (CCM_UNLIKELY(intX - min_normal >= Bits::exponent_mask - min_normal))
			{
				// TODO: Maybe handle division by zero here?

				// If x is NaN, return NaN
				if (intX == 0 || intX >= Bits::exponent_mask)
				{
					return support::fp::log_exceptional_result(x);
				}

				// If x is subnormal, normalize it
				intX = support::bit_cast<std::uint32_t>(x * 0x1p23F);
				intX -= 23 << 23;
			}

			// x = 2^expo * normVal. normVal is in range [k_logTableOff_flt, 2 * k_logTableOff_flt] and exact.
			// We split the range into N sub-intervals.
			// The i-th sub-interval contains normVal and c is near its center.
			const std::uint32_t tmp		= intX - k_log2TableOff_flt;
			const int i					= (tmp >> (23 - _internal::k_log2TableBitsFlt)) % k_log2TableN_flt; // NOLINT
			const std::uint32_t top		= tmp & 0xff800000;
			const std::uint32_t intNorm = intX - top;
			// NOLINTNEXTLINE
			const int expo					   = static_cast<std::int32_t>(tmp) >> 23;
			const ccm::double_t inverseCoeff   = log2_tab_values_flt[static_cast<unsigned long>(i)].invc;
			const ccm::double_t logarithmCoeff = log2_tab_values_flt[static_cast<unsigned long>(i)].logc;
			const auto normVal				   = static_cast<ccm::double_t>(support::bit_cast<float>(intNorm));

			// log2(x) = log1p(normVal/c-1)/ln2 + log2(c) + expo
			const ccm::double_t rem		= normVal * inverseCoeff - 1.0;
			const ccm::double_t result0 = logarithmCoeff + static_cast<ccm::double_t>(expo);

			// Pipelined polynomial evaluation to approximate log1p(r)/ln2.
			const ccm::double_t remSqr		   = rem * rem;
			ccm::double_t result			   = log2_poly_values_flt[1] * rem + log2_poly_values_flt[2];
			result							   = log2_poly_values_flt[0] * remSqr + result;
			const ccm::double_t polynomialTerm = log2_poly_values_flt[3] * rem + result0;
			result							   = result * remSqr + polynomialTerm;

			return static_cast<float>(result);
		}
	} // namespace impl

	constexpr float log2_float(float num) noexcept
	{
		return impl::log2_float_impl(num);
	}

} // namespace ccm::_internal

/// \endcond
