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
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/math_support.hpp"
#include "../../../__internal/types/fp_types.hpp"
#include "../../../__internal/types/number_pair.hpp"
#include "log2_data.hpp"

#include <cstdint> // IWYU pragma: keep

// TODO: Replace with more modern implementation.

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{
		inline constexpr auto internalLog2DataDbl	   = _internal::log2_data<double>();
		inline constexpr auto & log2_tab_values_dbl	   = log2_data<double>::tab;
		inline constexpr auto & log2_tab2_values_dbl   = log2_data<double>::tab2;
		inline constexpr auto & log2_poly_values_dbl   = internalLog2DataDbl.poly;
		inline constexpr auto & log2_poly1_values_dbl  = internalLog2DataDbl.poly1;
		constexpr auto log2_inverse_ln2_high_value_dbl = internalLog2DataDbl.invln2hi;
		constexpr auto log2_inverse_ln2_low_value_dbl  = internalLog2DataDbl.invln2lo;
		constexpr auto k_log2TableN_dbl				   = (1 << k_log2TableBitsDbl);
		constexpr auto k_log2TableOff_dbl			   = 0x3fe6000000000000;

		constexpr types::NumberPair<ccm::double_t> log2_linear_term(ccm::double_t rem) noexcept
		{
			constexpr auto high_mask = support::mask_trailing_zeros<std::uint64_t, 32>();
			const auto bits			 = support::bit_cast<std::uint64_t>(static_cast<double>(rem));
			const ccm::double_t hi	 = support::bit_cast<double>(bits & high_mask);
			const ccm::double_t lo	 = rem - hi;

			return {hi * log2_inverse_ln2_high_value_dbl, lo * log2_inverse_ln2_high_value_dbl + rem * log2_inverse_ln2_low_value_dbl};
		}

		constexpr double log2_double_impl(double x)
		{
			using Bits				  = support::fp::FPBits<double>;
			constexpr auto min_normal = Bits::min_normal().uintval();
			auto intX				  = support::bit_cast<std::uint64_t>(x);

			constexpr std::uint64_t low	 = support::bit_cast<std::uint64_t>(1.0 - 0x1.5b51p-5);
			constexpr std::uint64_t high = support::bit_cast<std::uint64_t>(1.0 + 0x1.6ab2p-5);

			// Handle special cases where x is very close to 1.0
			if (CCM_UNLIKELY(intX - low < high - low))
			{
				// Handle the case where x is exactly 1.0
				if (CCM_UNLIKELY(intX == support::bit_cast<std::uint64_t>(1.0)))
				{
					return 0.0;
				}

				const ccm::double_t rem		= x - 1.0;
				const auto linear			= log2_linear_term(rem);
				const ccm::double_t remSqr	= rem * rem; // rounding error: 0x1p-62.
				const ccm::double_t remQuad = remSqr * remSqr;

				// The Worst-case error is less than 0.55 ULP
				const ccm::double_t polynomialTerm = remSqr * (log2_poly1_values_dbl[0] + rem * log2_poly1_values_dbl[1]);
				const ccm::double_t result		   = linear.hi + polynomialTerm;
				ccm::double_t lowPart			   = linear.lo + (linear.hi - result + polynomialTerm);
				lowPart += remQuad *
						   (log2_poly1_values_dbl[2] + rem * log2_poly1_values_dbl[3] + remSqr * (log2_poly1_values_dbl[4] + rem * log2_poly1_values_dbl[5]) +
							remQuad * (log2_poly1_values_dbl[6] + rem * log2_poly1_values_dbl[7] +
									   remSqr * (log2_poly1_values_dbl[8] + rem * log2_poly1_values_dbl[9])));

				return result + lowPart;
			}

			if (CCM_UNLIKELY(intX - min_normal >= Bits::exponent_mask - min_normal))
			{
				if (intX == 0 || intX >= Bits::exponent_mask)
				{
					return support::fp::log_exceptional_result(x);
				}

				// x is subnormal, normalize it.
				intX = support::bit_cast<std::uint64_t>(x * 0x1p52); // 0x1p52 = 4.5036e+15 = 2^52
				intX -= 52ULL << 52;
			}

			// x = 2^expo normVal. normVal is in range [k_logTableOff_dbl, 2 * k_logTableOff_dbl) and exact.
			//  The range is split into N sub-intervals.
			// The ith sub-interval contains normVal and c is near its center.
			const std::uint64_t tmp = intX - k_log2TableOff_dbl;
			// NOLINTBEGIN
			std::int64_t i	  = (tmp >> (52 - _internal::k_log2TableBitsDbl)) % k_log2TableN_dbl;
			std::int64_t expo = static_cast<std::int64_t>(tmp) >> 52; // Arithmetic shift.
			// NOLINTEND
			const std::uint64_t intNorm		   = intX - (tmp & 0xfffULL << 52);
			const ccm::double_t inverseCoeff   = log2_tab_values_dbl[static_cast<unsigned long>(i)].invc;
			const ccm::double_t logarithmCoeff = log2_tab_values_dbl[static_cast<unsigned long>(i)].logc;
			const ccm::double_t normVal		   = support::bit_cast<double>(intNorm);
			const auto expoDbl				   = static_cast<double_t>(expo);

			// rounding error: 0x1p-55/N + 0x1p-65.
			const ccm::double_t rem =
				(normVal - log2_tab2_values_dbl[static_cast<unsigned long>(i)].chi - log2_tab2_values_dbl[static_cast<unsigned long>(i)].clo) * inverseCoeff;
			const auto linear = log2_linear_term(rem);

			// hi + lo = rem/ln2 + log2(c) + expo
			const ccm::double_t logExpoSum = expoDbl + logarithmCoeff;
			const ccm::double_t highPart   = logExpoSum + linear.hi;
			const ccm::double_t lowPart	   = logExpoSum - highPart + linear.hi + linear.lo;

			// log2(rem+1) = rem/ln2 + rem^2*poly(rem)
			// Evaluation is optimized assuming super scalar pipelined execution.
			const ccm::double_t remSqr	= rem * rem; // rounding error: 0x1p-62.
			const ccm::double_t remQuad = remSqr * remSqr;

			// Worst-case error if |result| > 0x1p-4: 0.550 ULP.
			// ~ 0.5 + 2/N/ln2 + abs-poly-error*0x1p56+0.003 ULP.
			const ccm::double_t polynomialTerm = log2_poly_values_dbl[0] + rem * log2_poly_values_dbl[1] +
												 remSqr * (log2_poly_values_dbl[2] + rem * log2_poly_values_dbl[3]) +
												 remQuad * (log2_poly_values_dbl[4] + rem * log2_poly_values_dbl[5]);

			return lowPart + remSqr * polynomialTerm + highPart;
		}
	} // namespace impl

	constexpr double log2_double(double num) noexcept
	{
		return impl::log2_double_impl(num);
	}

} // namespace ccm::_internal

/// \endcond
