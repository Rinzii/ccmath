/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Correctly-rounded regression coverage for the binary64 pow kernel. Each case pins the exact result bit pattern produced by MPFR (correctly rounded, with
// subnormalize) under all four IEEE rounding modes. The cases exercise the kernel paths that previously rounded faithfully rather than correctly:
//   - subnormal results reached through the 2^-512 scale (double rounding into the subnormal grid),
//   - over/underflow-adjacent results whose far-from-one base needs the e_x + log2(r) residual carried into the accurate double-double,
//   - large integer-exponent results whose double-double exponentiation-by-squaring underflowed its low limb, and
//   - negative-base integer exponents whose sign must be folded in before the directed rounding.

#include "ccmath/math/power/__pow/kernel.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cfenv>
#include <cstdint>
#include <cstring>

namespace
{
	double from_bits(std::uint64_t u)
	{
		double f{};
		std::memcpy(&f, &u, sizeof(f));
		return f;
	}

	std::uint64_t to_bits(double f)
	{
		std::uint64_t u{};
		std::memcpy(&u, &f, sizeof(u));
		return u;
	}

	struct CrCase
	{
		std::uint64_t base_bits;
		std::uint64_t exp_bits;
		std::array<std::uint64_t, 4> expected; // FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD
	};

	// Goldens generated with MPFR mpfr_pow at 53-bit target precision plus mpfr_subnormalize.
	constexpr CrCase kCases[] = {
		{0x405162815b601161ULL, 0xc064e4c1f2807ec5ULL, {0x000885d3ea823897ULL, 0x000885d3ea823897ULL, 0x000885d3ea823898ULL, 0x000885d3ea823897ULL}},
		{0x3f2e4ddb428b4ea2ULL, 0x4055200000000000ULL, {0x00248fc4d15a992fULL, 0x00248fc4d15a992fULL, 0x00248fc4d15a9930ULL, 0x00248fc4d15a992fULL}},
		{0x3ed92a0fe61fea87ULL, 0xc04d800000000000ULL, {0x7fe5ee51f641fc88ULL, 0x7fe5ee51f641fc88ULL, 0x7fe5ee51f641fc89ULL, 0x7fe5ee51f641fc88ULL}},
		{0x3fa7ce5b56028880ULL, 0xc06ce00000000000ULL, {0x7fd7dfa51b860ab3ULL, 0x7fd7dfa51b860ab3ULL, 0x7fd7dfa51b860ab4ULL, 0x7fd7dfa51b860ab3ULL}},
		{0xbff8652519a8b58aULL, 0xc06de00000000000ULL, {0xb6d7a6dd226e1be5ULL, 0xb6d7a6dd226e1be4ULL, 0xb6d7a6dd226e1be4ULL, 0xb6d7a6dd226e1be5ULL}},
		{0xbffc8a7c01dee76eULL, 0x4074700000000000ULL, {0xd1005d3d0c963798ULL, 0xd1005d3d0c963798ULL, 0xd1005d3d0c963798ULL, 0xd1005d3d0c963799ULL}},
		{0x4173b2e892108fcaULL, 0x4037000000000000ULL, {0x62dde05268d268ebULL, 0x62dde05268d268ebULL, 0x62dde05268d268ecULL, 0x62dde05268d268ebULL}},
		// nextafter(2^k) bases raised to integer powers: results sit just below a power of two with a sub-ulp tail the double-double cannot place, so the
		// exponent-tracked ipow must resolve the directed rounding. Tiny power, reciprocal of a tiny power, and a near-overflow power.
		{0x3c4fffffffffffffULL, 0x4031000000000000ULL, {0x024fffffffffffefULL, 0x024fffffffffffefULL, 0x024ffffffffffff0ULL, 0x024fffffffffffefULL}},
		{0x3ca0000000000001ULL, 0xc033000000000000ULL, {0x7edfffffffffffdaULL, 0x7edfffffffffffdaULL, 0x7edfffffffffffdbULL, 0x7edfffffffffffdaULL}},
		{0x429fffffffffffffULL, 0x4037000000000000ULL, {0x7dbfffffffffffe9ULL, 0x7dbfffffffffffe9ULL, 0x7dbfffffffffffeaULL, 0x7dbfffffffffffe9ULL}},
		// Negative base with integer exponent overflowing: directed rounding must keep the sign (positive even-power overflow vs negative odd-power overflow).
		{0xc4b2b5154aedb961ULL, 0x406dc00000000000ULL, {0x7ff0000000000000ULL, 0x7fefffffffffffffULL, 0x7ff0000000000000ULL, 0x7fefffffffffffffULL}},
		{0xc2886f7925646c38ULL, 0x4044800000000000ULL, {0xfff0000000000000ULL, 0xffefffffffffffffULL, 0xffefffffffffffffULL, 0xfff0000000000000ULL}},
		// x^(-1/2) = 1/sqrt(x) just past a power of two: a double-double 1/sqrt is a directed-mode ULP short, so an exact residual test pins the rounding
		// (cr_rsqrt).
		{0x3370000000000001ULL, 0xbfe0000000000000ULL, {0x462fffffffffffffULL, 0x462fffffffffffffULL, 0x4630000000000000ULL, 0x462fffffffffffffULL}},
		{0x336fffffffffffffULL, 0xbfe0000000000000ULL, {0x4630000000000000ULL, 0x4630000000000000ULL, 0x4630000000000001ULL, 0x4630000000000000ULL}},
		{0x3ff0000000000001ULL, 0xbfe0000000000000ULL, {0x3fefffffffffffffULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		// Integer power whose result is subnormal: the accurate squaring rounds straight onto the subnormal grid rather than double-rounding through the
		// kernel.
		{0x3b5fffffffffffffULL, 0x402c000000000000ULL, {0x000ffffffffffff9ULL, 0x000ffffffffffff9ULL, 0x000ffffffffffffaULL, 0x000ffffffffffff9ULL}},
	};

	// mpfr_pow at 53 bits gives the expected values. The boundary distances use 400 bits (https://doi.org/10.1145/1236463.1236468).
	constexpr CrCase kFastPathCases[] = {
		// Away from rounding boundaries.
		{0x4082fa5bbc314beaULL, 0xbfcff35ee21c8094ULL, {0x3fc9d92d90f0fb6aULL, 0x3fc9d92d90f0fb6aULL, 0x3fc9d92d90f0fb6bULL, 0x3fc9d92d90f0fb6aULL}},
		{0x3fd11a6c74aa4464ULL, 0xbfc08f88281301aeULL, {0x3ff2fa90b87b003eULL, 0x3ff2fa90b87b003eULL, 0x3ff2fa90b87b003fULL, 0x3ff2fa90b87b003eULL}},
		{0x406cb960aa89bc8eULL, 0xc002b53f8d931880ULL, {0x3ec937b2e170877fULL, 0x3ec937b2e170877eULL, 0x3ec937b2e170877fULL, 0x3ec937b2e170877eULL}},
		{0x401dffdacfd96348ULL, 0x3fec7c22fc6a7cacULL, {0x40180b0c24c55b08ULL, 0x40180b0c24c55b07ULL, 0x40180b0c24c55b08ULL, 0x40180b0c24c55b07ULL}},
		{0x3f58fd84a2a73a62ULL, 0xbfee006e7f6cabb6ULL, {0x407b546d10c0eeedULL, 0x407b546d10c0eeecULL, 0x407b546d10c0eeedULL, 0x407b546d10c0eeecULL}},
		{0x4019e1486f6d38a8ULL, 0x3fc75fa1c0c65104ULL, {0x3ff6802da96ba3b5ULL, 0x3ff6802da96ba3b5ULL, 0x3ff6802da96ba3b6ULL, 0x3ff6802da96ba3b5ULL}},
		// Within 3e-6 ulp of a midpoint, where rounding to nearest changes.
		{0x404311e58df94e6eULL, 0xc0049b34d041de2eULL, {0x3f1624c7c7f2c342ULL, 0x3f1624c7c7f2c342ULL, 0x3f1624c7c7f2c343ULL, 0x3f1624c7c7f2c342ULL}},
		{0x406d17f79bd80bf3ULL, 0xc0136919a0304290ULL, {0x3d8cc016840c2e73ULL, 0x3d8cc016840c2e72ULL, 0x3d8cc016840c2e73ULL, 0x3d8cc016840c2e72ULL}},
		{0x3f35b4afc59fbe14ULL, 0x3fce41914fafd0a4ULL, {0x3fc3426c8ca0b033ULL, 0x3fc3426c8ca0b032ULL, 0x3fc3426c8ca0b033ULL, 0x3fc3426c8ca0b032ULL}},
		{0x40bcc73d4cddb4ecULL, 0xbfea05f86253e76fULL, {0x3f4777658a63aab7ULL, 0x3f4777658a63aab7ULL, 0x3f4777658a63aab8ULL, 0x3f4777658a63aab7ULL}},
		{0x40236707fbf8c81eULL, 0xc00f04c788415fe0ULL, {0x3f238e05281a430dULL, 0x3f238e05281a430cULL, 0x3f238e05281a430dULL, 0x3f238e05281a430cULL}},
		{0x3f48dd515ef9302eULL, 0xbfecd5aed14ceadaULL, {0x40843c4f82bb9748ULL, 0x40843c4f82bb9747ULL, 0x40843c4f82bb9748ULL, 0x40843c4f82bb9747ULL}},
		// Within 1e-6 ulp of a double, where directed rounding changes.
		{0x401c7eeb239949a9ULL, 0x400e1ed4c603f581ULL, {0x40995f4b9fc88981ULL, 0x40995f4b9fc88981ULL, 0x40995f4b9fc88982ULL, 0x40995f4b9fc88981ULL}},
		{0x3fe2c5c77cd2ee3aULL, 0xbfffa5e626355466ULL, {0x4006f97c5d0ee259ULL, 0x4006f97c5d0ee258ULL, 0x4006f97c5d0ee259ULL, 0x4006f97c5d0ee258ULL}},
		{0x3ff9ac30d86bc22dULL, 0x40063db56950ee4fULL, {0x400dc8d5ece927bdULL, 0x400dc8d5ece927bcULL, 0x400dc8d5ece927bdULL, 0x400dc8d5ece927bcULL}},
		{0x4017bf3b76173fa4ULL, 0xbff9d535dc9d10dfULL, {0x3facdccdf31464d2ULL, 0x3facdccdf31464d1ULL, 0x3facdccdf31464d2ULL, 0x3facdccdf31464d1ULL}},
		{0x3ff39656469c5af2ULL, 0xbffe41767cee41acULL, {0x3fe5d40d3674caf4ULL, 0x3fe5d40d3674caf4ULL, 0x3fe5d40d3674caf5ULL, 0x3fe5d40d3674caf4ULL}},
		{0x3fc2f5c27a8d9204ULL, 0xc01da291d256150eULL, {0x413549bb64dee5ceULL, 0x413549bb64dee5cdULL, 0x413549bb64dee5ceULL, 0x413549bb64dee5cdULL}},
	};

	constexpr std::array<int, 4> kModes			 = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
	constexpr std::array<const char *, 4> kNames = {"FE_TONEAREST", "FE_TOWARDZERO", "FE_UPWARD", "FE_DOWNWARD"};
} // namespace

TEST(CcmathPowCorrectRounding, BinaryDoubleAllModes)
{
	const int saved = std::fegetround();
	for (const auto & c : kCases)
	{
		const double base = from_bits(c.base_bits);
		const double exp  = from_bits(c.exp_bits);
		for (std::size_t m = 0; m < kModes.size(); ++m)
		{
			std::fesetround(kModes[m]);
			const double got = ccm::_internal::gen::pow_gen<double>(base, exp);
			std::fesetround(saved);

			SCOPED_TRACE(kNames[m]);
			SCOPED_TRACE(c.base_bits);
			SCOPED_TRACE(c.exp_bits);
			EXPECT_EQ(to_bits(got), c.expected[m]);
		}
	}
	std::fesetround(saved);
}

TEST(CcmathPowCorrectRounding, FastPathAllModes)
{
	const int saved = std::fegetround();
	for (const auto & c : kFastPathCases)
	{
		const double base = from_bits(c.base_bits);
		const double exp  = from_bits(c.exp_bits);
		for (std::size_t m = 0; m < kModes.size(); ++m)
		{
			std::fesetround(kModes[m]);
			const double got = ccm::_internal::gen::pow_gen<double>(base, exp);
			std::fesetround(saved);

			SCOPED_TRACE(kNames[m]);
			SCOPED_TRACE(c.base_bits);
			SCOPED_TRACE(c.exp_bits);
			EXPECT_EQ(to_bits(got), c.expected[m]);
		}
	}
	std::fesetround(saved);
}

// Squaring the reduced argument can underflow even though the result rounds to 1 or an adjacent double.
TEST(CcmathPowCorrectRounding, FastPathTinyReducedArgumentDoesNotRaiseUnderflow)
{
	struct TinyCase
	{
		double base;
		double exp;
		std::array<double, 4> expected; // FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD
	};

	const TinyCase cases[] = {
		{1.5, 0x1.0p-600, {1.0, 1.0, 0x1.0000000000001p+0, 1.0}},
		{1.5, -0x1.0p-700, {1.0, 0x1.fffffffffffffp-1, 1.0, 0x1.fffffffffffffp-1}},
	};

	const int saved = std::fegetround();
	for (const auto & c : cases)
	{
		for (std::size_t m = 0; m < kModes.size(); ++m)
		{
			volatile double base = c.base;
			volatile double exp	 = c.exp;
			std::fesetround(kModes[m]);
			std::feclearexcept(FE_ALL_EXCEPT);
			const double got	= ccm::_internal::gen::pow_gen<double>(base, exp);
			const int underflow = std::fetestexcept(FE_UNDERFLOW);
			std::fesetround(saved);

			SCOPED_TRACE(kNames[m]);
			SCOPED_TRACE(c.exp);
			EXPECT_EQ(to_bits(got), to_bits(c.expected[m]));
			EXPECT_EQ(underflow, 0);
		}
	}
	std::fesetround(saved);
}

static_assert(ccm::_internal::gen::pow_gen<double>(0x1.dffdacfd96348p+2, 0x1.c7c22fc6a7cacp-1) == 0x1.80b0c24c55b08p+2);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.2fa5bbc314beap+9, -0x1.ff35ee21c8094p-3) == 0x1.9d92d90f0fb6ap-3);
// This result is within 2.4e-7 ulp of a midpoint and needs the double-double fallback.
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.311e58df94e6ep+5, -0x1.49b34d041de2ep+1) == 0x1.624c7c7f2c342p-14);

// These exponents are even, but doubling them overflows binary64.
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, 0x1p1023) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, -0x1p1023) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, 0x1.fffffffffffffp1023) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, -0x1.fffffffffffffp1023) == 1.0);
