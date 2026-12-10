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

#include "ccmath/__internal/math/expo/log_data.hpp"
#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fp/range_result.hpp"
#include "ccmath/__internal/types/fp_types.hpp"

#include <array>
#include <cstdint>
#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{
		constexpr auto internalLogDataFlt  = _internal::log_data<float>();
		constexpr auto log_tab_values_flt  = log_data<float>::tab;
		constexpr auto log_poly_values_flt = internalLogDataFlt.poly;
		constexpr auto log_ln2_value_flt   = internalLogDataFlt.ln2;
		constexpr auto k_logTableN_flt	   = (1u << k_logTableBitsFlt);
		constexpr auto k_logTableOff_flt   = 0x3f330000;

		constexpr float log_float_impl(float x)
		{
			double_t normVal{};
			double_t rem{};
			double_t remSqr{};
			double_t result{};
			double_t result0{};
			double_t inverseCoeff{};
			double_t logarithmCoeff{};

			std::uint32_t intX{};
			std::uint32_t intNorm{};
			std::uint32_t tmp{};

			int expo{};
			int i{};

			intX = support::float_to_uint32(x);

			// Correct the sign of zero with downward rounding when x is equal to 1.0
			if (CCM_UNLIKELY(intX == 0x3f800000))
			{
				return 0;
			}

			if (CCM_UNLIKELY(intX - 0x00800000 >= 0x7f800000 - 0x00800000))
			{
				if (intX == 0 || intX >= support::fp::FPBits<float>::exponent_mask)
				{
					return support::fp::log_exceptional_result(x);
				}

				// If x is subnormal then normalize it.
				intX = support::float_to_uint32(x * 0x1p23F);
				intX -= 23u << 23;
			}

			// x = 2^exp normVal. normVal is in range [k_logTableOff_flt, 2 * k_logTableOff_flt] and exact
			tmp			   = intX - k_logTableOff_flt;
			i			   = (tmp >> (23 - _internal::k_logTableBitsFlt)) % k_logTableN_flt; // NOLINT
			expo		   = static_cast<std::int32_t>(tmp) >> 23;
			intNorm		   = intX - (tmp & static_cast<std::uint32_t>(0x1ff << 23));
			inverseCoeff   = log_tab_values_flt.at(static_cast<unsigned long>(i)).invc;
			logarithmCoeff = log_tab_values_flt.at(static_cast<unsigned long>(i)).logc;
			normVal		   = static_cast<ccm::double_t>(support::uint32_to_float(intNorm));

			// log(x) = log1p(normVal / inverseCoeff - 1) + log(inverseCoeff) + expo * Ln2
			rem		= normVal * inverseCoeff - 1;
			result0 = logarithmCoeff + static_cast<double_t>(expo) * log_ln2_value_flt;

			remSqr = rem * rem;
			result = log_poly_values_flt[1] * rem + log_poly_values_flt[2];
			result = log_poly_values_flt[0] * remSqr + result;
			result = result * remSqr + (result0 + rem);

			return static_cast<float>(result);
		}

	} // namespace impl

	constexpr float log_float(float num) noexcept
	{
		return impl::log_float_impl(num);
	}

} // namespace ccm::_internal

/// \endcond
