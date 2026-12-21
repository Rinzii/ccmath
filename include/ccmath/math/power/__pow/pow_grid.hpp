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

#include "../../../__internal/math/accel/scalar.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/support/common_math_constants.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/narrow_eval.hpp"
#include "../../../__internal/support/multiply_add.hpp"
#include "../../../__internal/types/double_double.hpp"
#include "pow_impl.hpp"
#include "powf_data.hpp"

#include <cstdint>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen::impl::internal::impl
{
	namespace pow_grid
	{
		// Verify the Sollya coefficients and split slopes with python3 tools/proofs/math/power/pow_grid.py --sollya.

		// clang-format off
		inline constexpr double LOG_COEFFS[7] = {
			0x1.51d94ae0bf862p-10, -0x1.71547652b82f2p-1, 0x1.ec709dc39e3f9p-2,
			-0x1.715476569e004p-2, 0x1.2776c9722e1e3p-2, -0x1.ec6d470cf1aa1p-3,
			0x1.a07cbec8808ccp-3,
		};
		inline constexpr double EXP_COEFFS[5] = {
			0x1.ebfbdff82c58fp-15, 0x1.c6b08d70473ecp-23, 0x1.3b2ab6fb72cd8p-31,
			0x1.5d8821e49703ep-40, 0x1.430ac9ea0ed31p-49,
		};
		// LINEAR = 0x1.62e42fefa39efp-7 + 0x1.b9f806388aa64p-62
		alignas(64) inline constexpr types::DoubleDouble SLOPES[64] = {
			{0x1.62e43p-7, -0x1.05c610c8c0ff4p-35},
			{0x1.66c18p-7, 0x1.62a5bbb819edbp-32},
			{0x1.6aa99p-7, 0x1.d4959f385e916p-29},
			{0x1.6e9c9p-7, 0x1.daaf38cfac6f6p-31},
			{0x1.729a9p-7, -0x1.59eaad3fd2a02p-31},
			{0x1.76a3bp-7, -0x1.cd8f08166c384p-30},
			{0x1.7ab81p-7, -0x1.78c13f21a35ecp-29},
			{0x1.7ed7cp-7, 0x1.cab072d94cc39p-29},
			{0x1.8303p-7, 0x1.a101f2252e9a4p-30},
			{0x1.8739ep-7, -0x1.91110153a374bp-31},
			{0x1.8b7c8p-7, -0x1.ba3e313d6a8f8p-29},
			{0x1.8fcafp-7, 0x1.fd101a67ed75p-30},
			{0x1.94257p-7, 0x1.9ac61c245a327p-34},
			{0x1.988c1p-7, -0x1.8bcd0c6c1f387p-32},
			{0x1.9cfefp-7, 0x1.718af4e5fe9a2p-30},
			{0x1.a17e4p-7, -0x1.4f57a4910f298p-30},
			{0x1.a60a1p-7, 0x1.47227c126e8bdp-31},
			{0x1.aaa29p-7, 0x1.87438fb50a11bp-31},
			{0x1.af47ep-7, 0x1.75d8ab9e38618p-31},
			{0x1.b3fa2p-7, 0x1.3260a09d3e597p-29},
			{0x1.b8b98p-7, -0x1.8e3ed7ed128afp-33},
			{0x1.bd861p-7, 0x1.9b5d50b99745ep-29},
			{0x1.c2601p-7, -0x1.dedeba2e49c6cp-31},
			{0x1.c7479p-7, -0x1.fe91d07dd4623p-30},
			{0x1.cc3cbp-7, 0x1.718160106bbep-29},
			{0x1.d13fbp-7, 0x1.87145208812c3p-31},
			{0x1.d650ap-7, 0x1.732f8b2c66495p-29},
			{0x1.db6fcp-7, -0x1.9db86f6f0663cp-29},
			{0x1.e09d1p-7, 0x1.06b84078adeecp-29},
			{0x1.e5d8ep-7, -0x1.58c6a11636a7ep-30},
			{0x1.eb234p-7, -0x1.50673166e43e3p-30},
			{0x1.f07c6p-7, -0x1.83ae8ebea5d5p-30},
			{0x1.f5e46p-7, 0x1.4deae41ac2426p-29},
			{0x1.fb5b8p-7, -0x1.50ce28210142ep-33},
			{0x1.0070e8p-6, 0x1.96186afa42656p-29},
			{0x1.033bc8p-6, 0x1.daf2c65032e0dp-30},
			{0x1.060e7p-6, 0x1.599b9830ca192p-30},
			{0x1.08e8f8p-6, -0x1.491b884b5da98p-31},
			{0x1.0bcb7p-6, 0x1.d03bd6e918d04p-30},
			{0x1.0eb5f8p-6, -0x1.1b1b9970a3212p-30},
			{0x1.11a8ap-6, -0x1.7deb640aa2962p-29},
			{0x1.14a378p-6, 0x1.6ba29dc7f9914p-29},
			{0x1.17a6a8p-6, -0x1.72c18d0ca0764p-31},
			{0x1.1ab238p-6, 0x1.7a79ea957766ap-30},
			{0x1.1dc648p-6, 0x1.b74bfa71133ddp-31},
			{0x1.20e2fp-6, -0x1.75e4fb1570c7dp-29},
			{0x1.24084p-6, -0x1.efcb82a895e4p-30},
			{0x1.27365p-6, 0x1.ff2dbf506b5c6p-29},
			{0x1.2a6d48p-6, -0x1.5e6256b1c13b1p-31},
			{0x1.2dad3p-6, 0x1.7bafa598bb4dfp-31},
			{0x1.30f628p-6, 0x1.40a35114a997p-30},
			{0x1.344848p-6, 0x1.0d00daf6d4003p-29},
			{0x1.37a3bp-6, -0x1.976b7459db584p-29},
			{0x1.3b0868p-6, 0x1.9a3cbc7a8773dp-29},
			{0x1.3e76ap-6, -0x1.4b79a459264a4p-31},
			{0x1.41ee6p-6, 0x1.d0c7b12aa5ae1p-29},
			{0x1.456fdp-6, 0x1.59756ae8233bbp-29},
			{0x1.48fb08p-6, -0x1.fb34dbe3af827p-32},
			{0x1.4c902p-6, -0x1.5acdec04c787cp-29},
			{0x1.502f3p-6, -0x1.9e4c2b779185p-32},
			{0x1.53d858p-6, 0x1.20fffe55df3c5p-29},
			{0x1.578bb8p-6, 0x1.6b6ad58f2e2c4p-30},
			{0x1.5b4968p-6, 0x1.876e37711d9f9p-30},
			{0x1.5f1188p-6, -0x1.4fcea9015e8e6p-31},
		};
		// clang-format on

		using Bits = support::fp::FPBits<double>;

		// The low term can shift h - k outside [-1/2, 1/2]. The polynomial covers [-9/16, 9/16].
		CCM_ALWAYS_INLINE double reconstruct(double h, double l, double y6) noexcept
		{
			const double offset = h + 0x1.8p52;
			const double k		= offset - 0x1.8p52;
			const auto id		= Bits(offset).uintval();
			const auto & slope	= SLOPES[id & 63];
			const auto & value	= support::constants::EXP2_MID1[id & 63];

			// When |h-k| < |l| the error bound includes rounding of z - (h-k).
			const auto rem	= types::exact_add(h - k, l);
			const double z	= rem.hi;
			const double zh = (z + 0x1.8p27) - 0x1.8p27;
			// Both terms are multiples of 2^-52 and the sum is below 2.
			const double hi = value.hi + zh * slope.hi;
			const double u	= (z - zh) * slope.hi + (slope.lo * z + value.mid);
			const double z2 = z * z;
			const double a	= z * EXP_COEFFS[1] + EXP_COEFFS[0];
			const double b	= z * EXP_COEFFS[3] + EXP_COEFFS[2];
			const double p	= a + z2 * (b + z2 * EXP_COEFFS[4]);
			const double lo = (z2 * p) * value.hi + (u + rem.lo * slope.hi);

			// The bound includes reconstruction error and the logarithm error scaled by |64*y|.
			const double err   = hi * (0x1.8p-65 + Bits::abs_value(y6) * 0x1.8p-71);
			const double left  = hi + (lo - err);
			const double right = hi + (lo + err);
			if (left != right)
				return 0.0;

// The bias leaves k modulo 2^51 in the low bits, including for negative k.
#if defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_32)
			const auto shifted = _mm_slli_epi64(_mm_castpd_si128(_mm_set_sd(offset)), 46);
			const auto biased  = _mm_add_epi64(shifted, _mm_castpd_si128(_mm_set_sd(1.0)));
			const auto scale   = _mm_castsi128_pd(_mm_and_si128(biased, _mm_set_epi64x(0, 0x7ff0000000000000LL)));
			return left * _mm_cvtsd_f64(scale);
#else
			return left * Bits(Bits(1.0).uintval() + ((id & ~std::uint64_t{63}) << 46)).get_val();
#endif
		}
	} // namespace pow_grid

	// Only x = 1 can give a dyadic result here since the reduced denominator is at least 4096.
	CCM_ALWAYS_INLINE double bounded_pow(double base, double exp) noexcept
	{
		using Bits			= support::fp::FPBits<double>;
		const auto x		= Bits(base).uintval();
		const auto y		= Bits(exp).uintval() & ~Bits::sign_mask;
		const bool eligible = x - Bits(0x1p-8).uintval() < Bits(0x1p8).uintval() - Bits(0x1p-8).uintval() && x != Bits(1.0).uintval() &&
							  y - Bits(0x1p-20).uintval() < Bits(8.0).uintval() - Bits(0x1p-20).uintval() && (y & ((std::uint64_t{1} << 39) - 1)) != 0;
		if (!eligible || !support::fenv::rounding_mode_is_round_to_nearest())
			return 0.0;

		const double y6 = exp * 64.0;
		const auto i	= static_cast<unsigned>(x >> 45) & 127U;
		const auto e	= static_cast<int>(x >> 52) - 1023;
#if defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_32)
		// Keep both mantissas in XMM registers on Win32.
		const auto keep	 = _mm_castsi128_pd(_mm_set_epi64x(0, 0x000fffffffffffffLL));
		const auto value = _mm_or_pd(_mm_set_sd(1.0), _mm_and_pd(_mm_set_sd(base), keep));
		const double m	 = _mm_cvtsd_f64(value);
		const double c	 = _mm_cvtsd_f64(_mm_and_pd(value, _mm_castsi128_pd(_mm_set_epi64x(0, -(1LL << 45)))));
#else
		const double m = Bits((x & Bits::fraction_mask) | Bits(1.0).uintval()).get_val();
		const double c = Bits(Bits(m).uintval() & ~((std::uint64_t{1} << 45) - 1)).get_val();
#endif
		const auto r = support::constants::RD[i];
		// Both operations are exact on the 2^-60 grid since m - c needs at most 45 bits and r at most eight.
		const double d = rt::use_fused_multiply_add ? support::multiply_add(r, m, -1.0) : r * (m - c) + support::constants::CD[i];
		const auto & t = LOG2_R_TD[i];

		// The 2^-15 grid for d0 and 20 fraction bits in t.hi put the leading sum on a 2^-23 grid.
		const double d0		= (d + 0x1.8p37) - 0x1.8p37;
		constexpr double c0 = 369.0 / 256;
		const double hi		= (e + t.hi) + d0 * c0;
		const double p		= pow_quintic<1, true>(d, d * d, pow_grid::LOG_COEFFS);
		const double a		= (d - d0) * c0 + t.mid;
		const double lo		= d * (pow_grid::LOG_COEFFS[0] + d * p) + a;

		// The high product needs at most 24 + 27 bits so only the two low products contribute to the error.
		const double yhi = static_cast<double>(support::fp::narrow_eval(static_cast<float>(y6)));
		const double h	 = yhi * hi;
		const double l	 = (y6 - yhi) * hi + y6 * lo;
		return pow_grid::reconstruct(h, l, y6);
	}
} // namespace ccm::_internal::gen::impl::internal::impl

/// \endcond
