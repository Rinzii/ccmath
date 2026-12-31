/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/bit_cast.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "ccmath/math/power/pow.hpp"
#include "ccmath/math/power/sqrt.hpp"
#include "pow_rounding.hpp"
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cfenv>
#include <cstdint> // IWYU pragma: keep
#include <cstdlib>
#include <limits>

namespace
{
	using ccm::_internal::support::bit_cast;

	struct CrCase
	{
		std::uint64_t base_bits;
		std::uint64_t exp_bits;
		std::array<std::uint64_t, 4> expected; // Mode order: nearest / toward zero / upward / downward
	};

	// Goldens generated with MPFR mpfr_pow at 53-bit target precision plus mpfr_subnormalize.
	constexpr CrCase kCases[] = {
		{0x3feffffffffffffdULL, 0xbfd5555555555554ULL, {0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x402fbd3ea193ef77ULL, 0xc05c4d99697284e3ULL, {0x23b66a8076527f22ULL, 0x23b66a8076527f21ULL, 0x23b66a8076527f22ULL, 0x23b66a8076527f21ULL}},
		{0x3feffffffd3e1e26ULL, 0x42172874b7924910ULL, {0x346afaf8845fc23eULL, 0x346afaf8845fc23dULL, 0x346afaf8845fc23eULL, 0x346afaf8845fc23dULL}},
		{0x3feffffffd3e1e26ULL, 0xc2172874b7924910ULL, {0x4b72fa0da3b9c28fULL, 0x4b72fa0da3b9c28eULL, 0x4b72fa0da3b9c28fULL, 0x4b72fa0da3b9c28eULL}},
		{0x3ff0000001610eedULL, 0x42172874b7924910ULL, {0x4b73cc7a9c86d1a0ULL, 0x4b73cc7a9c86d19fULL, 0x4b73cc7a9c86d1a0ULL, 0x4b73cc7a9c86d19fULL}},
		{0x3ff0000001610eedULL, 0xc2172874b7924910ULL, {0x3469dc37a0839838ULL, 0x3469dc37a0839837ULL, 0x3469dc37a0839838ULL, 0x3469dc37a0839837ULL}},
		{0x22e1c03fd015a246ULL, 0x4001ab749968f96aULL, {0x00009b1351156c47ULL, 0x00009b1351156c47ULL, 0x00009b1351156c48ULL, 0x00009b1351156c47ULL}},
		{0x3fffffffffffffffULL, 0x406fe00000000000ULL, {0x4fdfffffffffff01ULL, 0x4fdfffffffffff01ULL, 0x4fdfffffffffff02ULL, 0x4fdfffffffffff01ULL}},
		{0x3fffffffffffffffULL, 0x4070000000000000ULL, {0x4fefffffffffff00ULL, 0x4fefffffffffff00ULL, 0x4fefffffffffff01ULL, 0x4fefffffffffff00ULL}},
		{0x3fffffffffffffffULL, 0x4070100000000000ULL, {0x4ffffffffffffeffULL, 0x4ffffffffffffeffULL, 0x4fffffffffffff00ULL, 0x4ffffffffffffeffULL}},
		{0x3fffffffffffffffULL, 0xc090000000000000ULL, {0x0004000000000080ULL, 0x0004000000000080ULL, 0x0004000000000081ULL, 0x0004000000000080ULL}},
		{0x3fefffffffffffffULL, 0x408ffc0000000000ULL, {0x3feffffffffffc01ULL, 0x3feffffffffffc00ULL, 0x3feffffffffffc01ULL, 0x3feffffffffffc00ULL}},

		{0x3ff0000000000002ULL, 0x4011000000000000ULL, {0x3ff0000000000009ULL, 0x3ff0000000000008ULL, 0x3ff0000000000009ULL, 0x3ff0000000000008ULL}},
		{0x3ff0000000000001ULL, 0xc015000000000000ULL, {0x3feffffffffffff6ULL, 0x3feffffffffffff5ULL, 0x3feffffffffffff6ULL, 0x3feffffffffffff5ULL}},
		{0x3ff0044000000000ULL, 0x40b0004000000000ULL, {0x40517e083b28daa7ULL, 0x40517e083b28daa7ULL, 0x40517e083b28daa8ULL, 0x40517e083b28daa7ULL}},
		{0x3feff78000000000ULL, 0xc0b0004000000000ULL, {0x405191d2fc27f4faULL, 0x405191d2fc27f4faULL, 0x405191d2fc27f4fbULL, 0x405191d2fc27f4faULL}},
		{0xbff0000000000001ULL, 0x433fffffffffffffULL, {0xc01d8e64b8d4ddaaULL, 0xc01d8e64b8d4ddaaULL, 0xc01d8e64b8d4ddaaULL, 0xc01d8e64b8d4ddabULL}},
		{0x3ff0000100000000ULL, 0x41c6000000000000ULL, {0x7f6939c9dd0d01c6ULL, 0x7f6939c9dd0d01c6ULL, 0x7f6939c9dd0d01c7ULL, 0x7f6939c9dd0d01c6ULL}},
		{0x3ff0000100000000ULL, 0x41c6000000000001ULL, {0x7f6939c9dd0d04eeULL, 0x7f6939c9dd0d04edULL, 0x7f6939c9dd0d04eeULL, 0x7f6939c9dd0d04edULL}},
		// Adjacent bases on opposite sides of the midpoint between zero and the least subnormal.
		{0x02dc8e4882d12352ULL, 0x3ff19a199999999aULL, {0, 0, 1, 0}},
		{0x02dc8e4882d12353ULL, 0x3ff19a199999999aULL, {1, 0, 1, 0}},
		{0x02dc8e4882d12354ULL, 0x3ff19a199999999aULL, {1, 0, 1, 0}},
		{0x405162815b601161ULL, 0xc064e4c1f2807ec5ULL, {0x000885d3ea823897ULL, 0x000885d3ea823897ULL, 0x000885d3ea823898ULL, 0x000885d3ea823897ULL}},
		{0x3f2e4ddb428b4ea2ULL, 0x4055200000000000ULL, {0x00248fc4d15a992fULL, 0x00248fc4d15a992fULL, 0x00248fc4d15a9930ULL, 0x00248fc4d15a992fULL}},
		{0x3ed92a0fe61fea87ULL, 0xc04d800000000000ULL, {0x7fe5ee51f641fc88ULL, 0x7fe5ee51f641fc88ULL, 0x7fe5ee51f641fc89ULL, 0x7fe5ee51f641fc88ULL}},
		{0x3fa7ce5b56028880ULL, 0xc06ce00000000000ULL, {0x7fd7dfa51b860ab3ULL, 0x7fd7dfa51b860ab3ULL, 0x7fd7dfa51b860ab4ULL, 0x7fd7dfa51b860ab3ULL}},
		{0xbff8652519a8b58aULL, 0xc06de00000000000ULL, {0xb6d7a6dd226e1be5ULL, 0xb6d7a6dd226e1be4ULL, 0xb6d7a6dd226e1be4ULL, 0xb6d7a6dd226e1be5ULL}},
		{0xbffc8a7c01dee76eULL, 0x4074700000000000ULL, {0xd1005d3d0c963798ULL, 0xd1005d3d0c963798ULL, 0xd1005d3d0c963798ULL, 0xd1005d3d0c963799ULL}},
		{0x4173b2e892108fcaULL, 0x4037000000000000ULL, {0x62dde05268d268ebULL, 0x62dde05268d268ebULL, 0x62dde05268d268ecULL, 0x62dde05268d268ebULL}},
		{0x3f70000000000001ULL, 0x4050000000000000ULL, {0x1ff0000000000040ULL, 0x1ff0000000000040ULL, 0x1ff0000000000041ULL, 0x1ff0000000000040ULL}},
		{0xc06fffffffffffffULL, 0xc04f800000000000ULL, {0xa070000000000020ULL, 0xa07000000000001fULL, 0xa07000000000001fULL, 0xa070000000000020ULL}},
		{0x406fffffffffffffULL, 0xc050000000000000ULL, {0x1ff0000000000020ULL, 0x1ff0000000000020ULL, 0x1ff0000000000021ULL, 0x1ff0000000000020ULL}},
		{0xbf70000000000001ULL, 0x4050400000000000ULL, {0x9f70000000000041ULL, 0x9f70000000000041ULL, 0x9f70000000000041ULL, 0x9f70000000000042ULL}},

		{0xb298000000000000ULL, 0x4014000000000000ULL, {0x800000000000007aULL, 0x8000000000000079ULL, 0x8000000000000079ULL, 0x800000000000007aULL}},
		{0x2559000000000000ULL, 0x4004000000000000ULL, {0x61a, 0x61a, 0x61b, 0x61a}},
		{0x0a94400000000000ULL, 0x3ff4000000000000ULL, {0x7a, 0x79, 0x7a, 0x79}},
		{0x4008000000000000ULL, 0x4041000000000000ULL, {0x434d9fe779881944ULL, 0x434d9fe779881944ULL, 0x434d9fe779881945ULL, 0x434d9fe779881944ULL}},
		{0xc022000000000000ULL, 0x4031000000000000ULL, {0xc34d9fe779881944ULL, 0xc34d9fe779881944ULL, 0xc34d9fe779881944ULL, 0xc34d9fe779881945ULL}},
		{0x422ffff000020000ULL, 0x3ff8000000000000ULL, {0x434fffe800060000ULL, 0x434fffe80005ffffULL, 0x434fffe800060000ULL, 0x434fffe80005ffffULL}},

		// 6561^(17/4) = 9^17 is a binary64 midpoint. Its adjacent inputs are inexact.
		{0x40b9a0ffffffffffULL, 0x4011000000000000ULL, {0x434d9fe779881940ULL, 0x434d9fe77988193fULL, 0x434d9fe779881940ULL, 0x434d9fe77988193fULL}},
		{0x40b9a10000000000ULL, 0x4010ffffffffffffULL, {0x434d9fe779881903ULL, 0x434d9fe779881903ULL, 0x434d9fe779881904ULL, 0x434d9fe779881903ULL}},
		{0x40b9a10000000000ULL, 0x4011000000000000ULL, {0x434d9fe779881944ULL, 0x434d9fe779881944ULL, 0x434d9fe779881945ULL, 0x434d9fe779881944ULL}},
		{0x40b9a10000000000ULL, 0x4011000000000001ULL, {0x434d9fe779881986ULL, 0x434d9fe779881985ULL, 0x434d9fe779881986ULL, 0x434d9fe779881985ULL}},
		{0x40b9a10000000001ULL, 0x4011000000000000ULL, {0x434d9fe779881949ULL, 0x434d9fe779881949ULL, 0x434d9fe77988194aULL, 0x434d9fe779881949ULL}},

		// Thirty-second powers near a power of two can lie on either side of a directed boundary.
		{0x09efffffffffff7fULL, 0x3ff0800000000000ULL, {0x083fffffffffff7bULL, 0x083fffffffffff7aULL, 0x083fffffffffff7bULL, 0x083fffffffffff7aULL}},
		{0x09efffffffffff80ULL, 0x3ff07fffffffffffULL, {0x0840000000000215ULL, 0x0840000000000214ULL, 0x0840000000000215ULL, 0x0840000000000214ULL}},
		{0x09efffffffffff80ULL, 0x3ff0800000000000ULL, {0x083fffffffffff7cULL, 0x083fffffffffff7cULL, 0x083fffffffffff7dULL, 0x083fffffffffff7cULL}},
		{0x09efffffffffff80ULL, 0x3ff0800000000001ULL, {0x083ffffffffffaceULL, 0x083ffffffffffaceULL, 0x083ffffffffffacfULL, 0x083ffffffffffaceULL}},
		{0x09efffffffffff81ULL, 0x3ff0800000000000ULL, {0x083fffffffffff7dULL, 0x083fffffffffff7dULL, 0x083fffffffffff7eULL, 0x083fffffffffff7dULL}},
		{0x09f0000000000010ULL, 0xbff0800000000000ULL, {0x779fffffffffffdfULL, 0x779fffffffffffdfULL, 0x779fffffffffffe0ULL, 0x779fffffffffffdfULL}},
		{0x09efffffffffffe0ULL, 0x3fef000000000000ULL, {0x0b9fffffffffffe1ULL, 0x0b9fffffffffffe0ULL, 0x0b9fffffffffffe1ULL, 0x0b9fffffffffffe0ULL}},

		// The same odd midpoint at a different scale and root degree.
		{0x0d1a553f8878fa04ULL, 0x3ff1000000000000ULL, {0x09ed9fe779881944ULL, 0x09ed9fe779881944ULL, 0x09ed9fe779881945ULL, 0x09ed9fe779881944ULL}},

		// The linear term at a power of two lands on a midpoint or a directed endpoint.
		{0x51efffffffffffe0ULL, 0x4000400000000000ULL, {0x647fffffffffffbfULL, 0x647fffffffffffbfULL, 0x647fffffffffffc0ULL, 0x647fffffffffffbfULL}},
		{0x03efffffffffffc0ULL, 0x3fef800000000000ULL, {0x04dfffffffffffc1ULL, 0x04dfffffffffffc0ULL, 0x04dfffffffffffc1ULL, 0x04dfffffffffffc0ULL}},
		{0x03f0000000000040ULL, 0x3fef800000000000ULL, {0x04e000000000003fULL, 0x04e000000000003eULL, 0x04e000000000003fULL, 0x04e000000000003eULL}},
		{0x1ff0000000000040ULL, 0xbff0400000000000ULL, {0x606fffffffffff7eULL, 0x606fffffffffff7eULL, 0x606fffffffffff7fULL, 0x606fffffffffff7eULL}},
		{0x3ff0000000000040ULL, 0x3fef800000000000ULL, {0x3ff000000000003fULL, 0x3ff000000000003eULL, 0x3ff000000000003fULL, 0x3ff000000000003eULL}},

		// Identity and reciprocal at both ends of the normal range.
		{0x0003fffffffffffcULL, 0x3ff0000000000000ULL, {0x0003fffffffffffcULL, 0x0003fffffffffffcULL, 0x0003fffffffffffcULL, 0x0003fffffffffffcULL}},
		{0x8003fffffffffffcULL, 0x3ff0000000000000ULL, {0x8003fffffffffffcULL, 0x8003fffffffffffcULL, 0x8003fffffffffffcULL, 0x8003fffffffffffcULL}},
		{0x0004000000000001ULL, 0xbff0000000000000ULL, {0x7feffffffffffff8ULL, 0x7feffffffffffff8ULL, 0x7feffffffffffff9ULL, 0x7feffffffffffff8ULL}},
		{0x8004000000000001ULL, 0xbff0000000000000ULL, {0xffeffffffffffff8ULL, 0xffeffffffffffff8ULL, 0xffeffffffffffff8ULL, 0xffeffffffffffff9ULL}},
		{0x7fd0000000000002ULL, 0xbff0000000000000ULL, {0x000ffffffffffffeULL, 0x000ffffffffffffeULL, 0x000fffffffffffffULL, 0x000ffffffffffffeULL}},
		{0x0004000000000000ULL, 0xbff0000000000000ULL, {0x7ff0000000000000ULL, 0x7fefffffffffffffULL, 0x7ff0000000000000ULL, 0x7fefffffffffffffULL}},
		{0x8004000000000000ULL, 0xbff0000000000000ULL, {0xfff0000000000000ULL, 0xffefffffffffffffULL, 0xffefffffffffffffULL, 0xfff0000000000000ULL}},

		// Exponents too small to reach the nearest midpoint still distinguish the two directed endpoints.
		{0x3fe0000000000000ULL, 0x0000000000000001ULL, {0x3ff0000000000000ULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x3fe0000000000000ULL, 0x8000000000000001ULL, {0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x4000000000000000ULL, 0x0000000000000001ULL, {0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x4000000000000000ULL, 0x8000000000000001ULL, {0x3ff0000000000000ULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x3fefffffffffffffULL, 0x0000000000000001ULL, {0x3ff0000000000000ULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x3ff0000000000001ULL, 0x8000000000000001ULL, {0x3ff0000000000000ULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x7fefffffffffffffULL, 0x3bd0000000000000ULL, {0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x0000000000000001ULL, 0xbbd0000000000000ULL, {0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},

		// Squaring or reciprocating a square then scaling to subnormal can round twice.
		{0x1ff0000000000001ULL, 0x4000000000000000ULL, {0x0004000000000001ULL, 0x0004000000000000ULL, 0x0004000000000001ULL, 0x0004000000000000ULL}},
		{0x9ff0000000000001ULL, 0x4000000000000000ULL, {0x0004000000000001ULL, 0x0004000000000000ULL, 0x0004000000000001ULL, 0x0004000000000000ULL}},
		{0x5fe0000000000001ULL, 0xc000000000000000ULL, {0x000ffffffffffffeULL, 0x000ffffffffffffeULL, 0x000fffffffffffffULL, 0x000ffffffffffffeULL}},
		{0xdfe0000000000001ULL, 0xc000000000000000ULL, {0x000ffffffffffffeULL, 0x000ffffffffffffeULL, 0x000fffffffffffffULL, 0x000ffffffffffffeULL}},
		{0x1e60000000000000ULL, 0x4000000000000000ULL, {0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL}},
		{0x6180000000000000ULL, 0xc000000000000000ULL, {0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL}},
		{0x5fefffffffffffffULL, 0x4000000000000000ULL, {0x7feffffffffffffeULL, 0x7feffffffffffffeULL, 0x7fefffffffffffffULL, 0x7feffffffffffffeULL}},
		{0x5ff0000000000000ULL, 0x4000000000000000ULL, {0x7ff0000000000000ULL, 0x7fefffffffffffffULL, 0x7ff0000000000000ULL, 0x7fefffffffffffffULL}},
		{0x1ff0000000000000ULL, 0xc000000000000000ULL, {0x7ff0000000000000ULL, 0x7fefffffffffffffULL, 0x7ff0000000000000ULL, 0x7fefffffffffffffULL}},

		// Neighbors of perfect eighth powers round close to a binary64 endpoint.
		{0x0003ffffffffffffULL, 0x3fec000000000000ULL, {0x07effffffffffff9ULL, 0x07effffffffffff8ULL, 0x07effffffffffff9ULL, 0x07effffffffffff8ULL}},
		{0x4055fdb03fffffffULL, 0x3fec000000000000ULL, {0x404921edffffffffULL, 0x404921edfffffffeULL, 0x404921edffffffffULL, 0x404921edfffffffeULL}},
		{0x4055fdb040000001ULL, 0x3fec000000000000ULL, {0x404921ee00000001ULL, 0x404921ee00000000ULL, 0x404921ee00000001ULL, 0x404921ee00000000ULL}},

		// A subnormal base just above a power of two gives reciprocal powers just below powers of two.
		{0x0004000000000001ULL, 0xbfc0000000000000ULL, {0x47efffffffffffffULL, 0x47efffffffffffffULL, 0x47f0000000000000ULL, 0x47efffffffffffffULL}},
		{0x0004000000000001ULL, 0xbfe8000000000000ULL, {0x6feffffffffffffaULL, 0x6feffffffffffffaULL, 0x6feffffffffffffbULL, 0x6feffffffffffffaULL}},

		// Sixteenth roots near a power of two can also cross the directed boundary.
		{0x02f0000000000008ULL, 0xbfee000000000000ULL, {0x791ffffffffffff1ULL, 0x791ffffffffffff1ULL, 0x791ffffffffffff2ULL, 0x791ffffffffffff1ULL}},
		{0x02f0000000000008ULL, 0xbfd4000000000000ULL, {0x52fffffffffffffbULL, 0x52fffffffffffffbULL, 0x52fffffffffffffcULL, 0x52fffffffffffffbULL}},

		// Bases immediately below powers of two give results with a sub-ulp tail.
		{0x3c4fffffffffffffULL, 0x4031000000000000ULL, {0x024fffffffffffefULL, 0x024fffffffffffefULL, 0x024ffffffffffff0ULL, 0x024fffffffffffefULL}},
		{0x3ca0000000000001ULL, 0xc033000000000000ULL, {0x7edfffffffffffdaULL, 0x7edfffffffffffdaULL, 0x7edfffffffffffdbULL, 0x7edfffffffffffdaULL}},
		{0x429fffffffffffffULL, 0x4037000000000000ULL, {0x7dbfffffffffffe9ULL, 0x7dbfffffffffffe9ULL, 0x7dbfffffffffffeaULL, 0x7dbfffffffffffe9ULL}},

		// Negative bases with even and odd exponents at overflow.
		{0xc4b2b5154aedb961ULL, 0x406dc00000000000ULL, {0x7ff0000000000000ULL, 0x7fefffffffffffffULL, 0x7ff0000000000000ULL, 0x7fefffffffffffffULL}},
		{0xc2886f7925646c38ULL, 0x4044800000000000ULL, {0xfff0000000000000ULL, 0xffefffffffffffffULL, 0xffefffffffffffffULL, 0xfff0000000000000ULL}},

		// Reciprocal square roots just past powers of two.
		{0x3370000000000001ULL, 0xbfe0000000000000ULL, {0x462fffffffffffffULL, 0x462fffffffffffffULL, 0x4630000000000000ULL, 0x462fffffffffffffULL}},
		{0x336fffffffffffffULL, 0xbfe0000000000000ULL, {0x4630000000000000ULL, 0x4630000000000000ULL, 0x4630000000000001ULL, 0x4630000000000000ULL}},
		{0x3ff0000000000001ULL, 0xbfe0000000000000ULL, {0x3fefffffffffffffULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},

		// Integer powers at the subnormal boundary.
		{0x3b5fffffffffffffULL, 0x402c000000000000ULL, {0x000ffffffffffff9ULL, 0x000ffffffffffff9ULL, 0x000ffffffffffffaULL, 0x000ffffffffffff9ULL}},

		// The neighbors of 81 have inexact fourth roots. The reciprocal fourth root of 81 is 1/3.
		{0x40543fffffffffffULL, 0x3fe8000000000000ULL, {0x403affffffffffffULL, 0x403afffffffffffeULL, 0x403affffffffffffULL, 0x403afffffffffffeULL}},
		{0x4054400000000001ULL, 0x3fe8000000000000ULL, {0x403b000000000001ULL, 0x403b000000000000ULL, 0x403b000000000001ULL, 0x403b000000000000ULL}},
		{0x4054400000000000ULL, 0xbfd0000000000000ULL, {0x3fd5555555555555ULL, 0x3fd5555555555555ULL, 0x3fd5555555555556ULL, 0x3fd5555555555555ULL}},

		{0x00260c93c7fbb5f0ULL, 0x3ff0087db6fb4ffeULL, {0x000a2cfc48fa9f31ULL, 0x000a2cfc48fa9f30ULL, 0x000a2cfc48fa9f31ULL, 0x000a2cfc48fa9f30ULL}},
		{0x0026cea51606840cULL, 0x3ff0061104718077ULL, {0x000ffffffffffbd3ULL, 0x000ffffffffffbd3ULL, 0x000ffffffffffbd4ULL, 0x000ffffffffffbd3ULL}},
		{0x40102fa43a970685ULL, 0xc07fb26b1f74bf23ULL, {0x00096d0f2322e795ULL, 0x00096d0f2322e794ULL, 0x00096d0f2322e795ULL, 0x00096d0f2322e794ULL}},
		{0x401049eb17a4e201ULL, 0xc07f953859746a54ULL, {0x0004f4011048683bULL, 0x0004f4011048683bULL, 0x0004f4011048683cULL, 0x0004f4011048683bULL}},

		{0x3feffffffffffffdULL, 0xbfeffffffffffffdULL, {0x3ff0000000000001ULL, 0x3ff0000000000001ULL, 0x3ff0000000000002ULL, 0x3ff0000000000001ULL}},
		{0x3ff0000000000001ULL, 0xbfd0000000000001ULL, {0x3fefffffffffffffULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x3ff0000000000008ULL, 0xbfd0000000000005ULL, {0x3feffffffffffffcULL, 0x3feffffffffffffcULL, 0x3feffffffffffffdULL, 0x3feffffffffffffcULL}},
		{0x3feffffffffffffaULL, 0xbfc5555555555553ULL, {0x3ff0000000000001ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x3fefffffffffffe0ULL, 0x3ff8000000000006ULL, {0x3fefffffffffffd0ULL, 0x3fefffffffffffd0ULL, 0x3fefffffffffffd1ULL, 0x3fefffffffffffd0ULL}},
		{0x4000000000000000ULL, 0x3ca71547652b82feULL, {0x3ff0000000000001ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x0000000000000001ULL, 0x3bf6022c3c3aa5e5ULL, {0x3fefffffffffffffULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x07efffffffffff80ULL, 0x3ff2400000000000ULL, {0x000fffffffffffb7ULL, 0x000fffffffffffb7ULL, 0x000fffffffffffb8ULL, 0x000fffffffffffb7ULL}},
		{0x6befffffffffffc0ULL, 0x3ff7400000000000ULL, {0x7fdfffffffffffa3ULL, 0x7fdfffffffffffa3ULL, 0x7fdfffffffffffa4ULL, 0x7fdfffffffffffa3ULL}},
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

		// Within 3e-6 ulp of a round-to-nearest midpoint.
		{0x404311e58df94e6eULL, 0xc0049b34d041de2eULL, {0x3f1624c7c7f2c342ULL, 0x3f1624c7c7f2c342ULL, 0x3f1624c7c7f2c343ULL, 0x3f1624c7c7f2c342ULL}},
		{0x406d17f79bd80bf3ULL, 0xc0136919a0304290ULL, {0x3d8cc016840c2e73ULL, 0x3d8cc016840c2e72ULL, 0x3d8cc016840c2e73ULL, 0x3d8cc016840c2e72ULL}},
		{0x3f35b4afc59fbe14ULL, 0x3fce41914fafd0a4ULL, {0x3fc3426c8ca0b033ULL, 0x3fc3426c8ca0b032ULL, 0x3fc3426c8ca0b033ULL, 0x3fc3426c8ca0b032ULL}},
		{0x40bcc73d4cddb4ecULL, 0xbfea05f86253e76fULL, {0x3f4777658a63aab7ULL, 0x3f4777658a63aab7ULL, 0x3f4777658a63aab8ULL, 0x3f4777658a63aab7ULL}},
		{0x40236707fbf8c81eULL, 0xc00f04c788415fe0ULL, {0x3f238e05281a430dULL, 0x3f238e05281a430cULL, 0x3f238e05281a430dULL, 0x3f238e05281a430cULL}},
		{0x3f48dd515ef9302eULL, 0xbfecd5aed14ceadaULL, {0x40843c4f82bb9748ULL, 0x40843c4f82bb9747ULL, 0x40843c4f82bb9748ULL, 0x40843c4f82bb9747ULL}},

		// Within 1e-6 ulp of a directed-rounding boundary.
		{0x401c7eeb239949a9ULL, 0x400e1ed4c603f581ULL, {0x40995f4b9fc88981ULL, 0x40995f4b9fc88981ULL, 0x40995f4b9fc88982ULL, 0x40995f4b9fc88981ULL}},
		{0x3fe2c5c77cd2ee3aULL, 0xbfffa5e626355466ULL, {0x4006f97c5d0ee259ULL, 0x4006f97c5d0ee258ULL, 0x4006f97c5d0ee259ULL, 0x4006f97c5d0ee258ULL}},
		{0x3ff9ac30d86bc22dULL, 0x40063db56950ee4fULL, {0x400dc8d5ece927bdULL, 0x400dc8d5ece927bcULL, 0x400dc8d5ece927bdULL, 0x400dc8d5ece927bcULL}},
		{0x4017bf3b76173fa4ULL, 0xbff9d535dc9d10dfULL, {0x3facdccdf31464d2ULL, 0x3facdccdf31464d1ULL, 0x3facdccdf31464d2ULL, 0x3facdccdf31464d1ULL}},
		{0x3ff39656469c5af2ULL, 0xbffe41767cee41acULL, {0x3fe5d40d3674caf4ULL, 0x3fe5d40d3674caf4ULL, 0x3fe5d40d3674caf5ULL, 0x3fe5d40d3674caf4ULL}},
		{0x3fc2f5c27a8d9204ULL, 0xc01da291d256150eULL, {0x413549bb64dee5ceULL, 0x413549bb64dee5cdULL, 0x413549bb64dee5ceULL, 0x413549bb64dee5cdULL}},

		{0x3f70000000000001ULL, 0x4030000000000000ULL, {0x37f0000000000010ULL, 0x37f0000000000010ULL, 0x37f0000000000011ULL, 0x37f0000000000010ULL}},
		{0xc06fffffffffffffULL, 0xc02e000000000000ULL, {0xb870000000000008ULL, 0xb870000000000007ULL, 0xb870000000000007ULL, 0xb870000000000008ULL}},
		{0xbff0000000000001ULL, 0x402e000000000000ULL, {0xbff000000000000fULL, 0xbff000000000000fULL, 0xbff000000000000fULL, 0xbff0000000000010ULL}},
		{0x3fefffffffffffffULL, 0x3fe0000000000000ULL, {0x3fefffffffffffffULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL, 0x3fefffffffffffffULL}},
		{0x3ff0000000000001ULL, 0x3fe0000000000000ULL, {0x3ff0000000000000ULL, 0x3ff0000000000000ULL, 0x3ff0000000000001ULL, 0x3ff0000000000000ULL}},
		{0x7fefffffffffffffULL, 0x3fe0000000000000ULL, {0x5fefffffffffffffULL, 0x5fefffffffffffffULL, 0x5ff0000000000000ULL, 0x5fefffffffffffffULL}},
		{0x3fefffffffffffffULL, 0x4000000000000000ULL, {0x3feffffffffffffeULL, 0x3feffffffffffffeULL, 0x3fefffffffffffffULL, 0x3feffffffffffffeULL}},
		{0x4020000000000000ULL, 0x4065556aaaaaaaabULL, {0x5ff0163da9fb338fULL, 0x5ff0163da9fb338eULL, 0x5ff0163da9fb338fULL, 0x5ff0163da9fb338eULL}},
	};

	constexpr auto & kModes						 = ccm::test::kCcmathRoundingModes;
	constexpr std::array<const char *, 4> kNames = {"FE_TONEAREST", "FE_TOWARDZERO", "FE_UPWARD", "FE_DOWNWARD"};
} // namespace

TEST(CcmathPowCorrectRounding, BinaryDoubleAllModes)
{
	const int saved = std::fegetround();

	for (const auto & c : kCases)
	{
		for (std::size_t m = 0; m < kModes.size(); ++m)
		{
			SCOPED_TRACE(kNames[m]);
			SCOPED_TRACE(c.base_bits);
			SCOPED_TRACE(c.exp_bits);
			std::fesetround(kModes[m]);
			ccm::test::ExpectPowRounding(bit_cast<double>(c.base_bits),
										 bit_cast<double>(c.exp_bits),
										 kModes[m],
										 bit_cast<double>(c.expected[m]),
										 bit_cast<double>(c.expected[3]),
										 bit_cast<double>(c.expected[2]));
		}
	}

	std::fesetround(saved);
}

TEST(CcmathPowCorrectRounding, UnresolvedFinalRounding)
{
	using ccm::_internal::gen::impl::internal::impl::pow_wide;
	const ccm::test::ScopedRoundingMode nearest(FE_TONEAREST);
	ASSERT_TRUE(nearest.active());

	EXPECT_EQ(pow_wide(1.0, 1, -1075.0, -1075, 0, false), 0.0);

#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
	#if defined(GTEST_HAS_DEATH_TEST) && GTEST_HAS_DEATH_TEST
		#ifdef CCM_CONFIG_FREESTANDING
	constexpr auto diagnostic = "";
		#else
	constexpr auto diagnostic = "CCMath: rounding failure in pow";
		#endif
	EXPECT_EXIT(static_cast<void>(pow_wide(1.0, 1, -1075.0, -1075, 0)), ::testing::ExitedWithCode(EXIT_FAILURE), diagnostic);
	EXPECT_EXIT(static_cast<void>(pow_wide<float>(1.0, 1, -150.0, -150, 0)), ::testing::ExitedWithCode(EXIT_FAILURE), diagnostic);
	#endif
#else
	EXPECT_EQ(pow_wide(1.0, 1, -1075.0, -1075, 0), 0.0);
#endif
}

TEST(CcmathPowCorrectRounding, UnderflowMidpoints)
{
	using ccm::test::runtime_value;

#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	using D = ccm::_internal::support::fp::FPBits<double>;
	using F = ccm::_internal::support::fp::FPBits<float>;
	static_assert(D{ccm::pow(-2.0, -1075.0)}.uintval() == 0x8000000000000000ULL);
	static_assert(D{ccm::pow(0x1p-1024, 1075.0 / 1024.0)}.uintval() == 0);
	static_assert(F{ccm::powf(0x1p-128F, 150.0F / 128.0F)}.uintval() == 0);
	static_assert(D{ccm::pow(-4.0, -537.5)}.is_nan());
	static_assert(D{ccm::pow(2.0, -1075.0 + 0x1p-42)}.uintval() == 1);
	static_assert(D{ccm::pow(2.0, -1075.0 - 0x1p-42)}.uintval() == 0);
	static_assert(D{ccm::pow(3.0, -1075.0)}.uintval() == 0);
#endif

	{
		const ccm::test::ScopedRoundingMode nearest(FE_TONEAREST);
		ASSERT_TRUE(nearest.active());
		EXPECT_TRUE(std::isnan(ccm::pow(runtime_value(-4.0), -537.5)));
		ccm::test::ExpectFpEq(ccm::pow(runtime_value(2.0), -1075.0 + 0x1p-42), 0x1p-1074);
		ccm::test::ExpectFpEq(ccm::pow(runtime_value(2.0), -1075.0 - 0x1p-42), 0.0);
		ccm::test::ExpectFpEq(ccm::pow(runtime_value(3.0), -1075.0), 0.0);

		if constexpr (std::numeric_limits<long double>::digits == 64 && std::numeric_limits<long double>::min_exponent == -16381)
		{
			// In binary80, 2^-16446 is half the smallest subnormal.
			const long double halfway = ccm::pow(runtime_value(2.0L), -16446.0L);
			EXPECT_EQ(halfway, 0.0L);
			EXPECT_FALSE(std::signbit(halfway));
			EXPECT_EQ(ccm::pow(runtime_value(2.0L), -16445.0L), std::numeric_limits<long double>::denorm_min());
		}
	}

	for (const auto mode : kModes)
	{
		SCOPED_TRACE(mode);
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		const double positive = mode == FE_UPWARD ? 0x1p-1074 : 0.0;
		const double negative = mode == FE_DOWNWARD ? -0x1p-1074 : -0.0;
		ccm::test::ExpectFpEq(ccm::pow(runtime_value(0.5), 1075.0), positive);
		ccm::test::ExpectFpEq(ccm::pow(runtime_value(0x1p-1024), 1075.0 / 1024.0), positive);
		ccm::test::ExpectFpEq(ccm::pow(runtime_value(-2.0), -1075.0), negative);

		ccm::test::ExpectFpEq(ccm::powf(runtime_value(0x1p-128F), 150.0F / 128.0F), mode == FE_UPWARD ? 0x1p-149F : 0.0F);
		ccm::test::ExpectFpEq(ccm::powf(runtime_value(-4.0F), -75.0F), mode == FE_DOWNWARD ? -0x1p-149F : -0.0F);
	}
}

TEST(CcmathPowCorrectRounding, ResolvedPowersDoNotExit)
{
	using ccm::test::runtime_value;
	const ccm::test::ScopedRoundingMode nearest(FE_TONEAREST);
	ASSERT_TRUE(nearest.active());

	ccm::test::ExpectFpEq(ccm::pow(runtime_value(2.0), -1075.0), 0.0);
	ccm::test::ExpectFpEq(ccm::powf(runtime_value(2.0F), -150.0F), 0.0F);
	EXPECT_EQ(ccm::pow(runtime_value(2.0), 1024.0), std::numeric_limits<double>::infinity());
	EXPECT_EQ(ccm::pow(runtime_value(2.0), 0.5), 0x1.6a09e667f3bcdp+0);
	EXPECT_TRUE(ccm::_internal::support::fp::FPBits<double>(ccm::pow(runtime_value(-2.0), 0.5)).is_nan());
}

#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
TEST(CcmathPowCorrectRounding, FloatRetryRoundsDirectlyToFloat)
{
	for (const auto mode : kModes)
	{
		const ccm::test::ScopedRoundingMode rounding(mode);
		ASSERT_TRUE(rounding.active());

		const float expected = mode == FE_DOWNWARD || mode == FE_TOWARDZERO ? 0x1.fffffep-1F : 1.0F;
		EXPECT_EQ(ccm::powf(ccm::test::runtime_value(1.5F), -0x1p-100F), expected);
	}
}
#endif

TEST(CcmathPowCorrectRounding, ScaledMantissaAtSubnormalMidpoints)
{
	using ccm::_internal::gen::impl::internal::impl::pow_int_detail::reconstruct_scaled;
	constexpr double tiny = 0x1p-60;

	for (const double sign : {1.0, -1.0})
	{
		EXPECT_EQ(bit_cast<std::uint64_t>(reconstruct_scaled({sign, sign * tiny}, -1075, FE_TONEAREST)), bit_cast<std::uint64_t>(sign * 0x1p-1074));
		EXPECT_EQ(bit_cast<std::uint64_t>(reconstruct_scaled({sign, 0.0}, -1075, FE_TONEAREST)), bit_cast<std::uint64_t>(sign * 0.0));
		EXPECT_EQ(bit_cast<std::uint64_t>(reconstruct_scaled({1.5 * sign, -sign * tiny}, -1074, FE_TONEAREST)), bit_cast<std::uint64_t>(sign * 0x1p-1074));
		EXPECT_EQ(bit_cast<std::uint64_t>(reconstruct_scaled({1.5 * sign, 0.0}, -1074, FE_TONEAREST)), bit_cast<std::uint64_t>(sign * 0x1p-1073));
	}
}

TEST(CcmathPowCorrectRounding, ReciprocalRootNeighboringEstimates)
{
	using ccm::_internal::gen::impl::internal::impl::pow_int_detail::round_small_dyadic;
	constexpr std::uint64_t mantissa = std::uint64_t{1} << 52;

	for (const int mode : kModes)
	{
		const auto expected = mode == FE_UPWARD || mode == FE_TONEAREST ? 0x3fe6a09e667f3bcdULL : 0x3fe6a09e667f3bccULL;

		for (const auto estimate : {bit_cast<double>(expected - 1), bit_cast<double>(expected + 1), 0.5, 1.0})
		{
			const double rounded = round_small_dyadic<1, 2>(mantissa, 1, -1, 2, estimate, mode);
			EXPECT_EQ(bit_cast<std::uint64_t>(rounded), expected);
		}
	}
}

TEST(CcmathPowCorrectRounding, ExactFractionalPowersAllModes)
{
	struct Case
	{
		double base;
		double exponent;
		double expected;
	};

	constexpr Case cases[] = {
		{81.0, 0.75, 27.0},
		{625.0, 0.75, 125.0},
		{6561.0, 0.375, 27.0},
		{2401.0, 1.25, 16807.0},
		{1853020188851841.0, 33.0 / 32.0, 5559060566555523.0}, // (3^32)^(33/32) = 3^33
		{81.0 / 16.0, 0.75, 27.0 / 8.0},
		{0x1.44p-1066, 0.25, 0x1.8p-267},
		{0x1p-8, 134.25, 0x1p-1074},
		{0x1p-1024, -0x1p-10, 2.0},
	};
	const int saved = std::fegetround();

	for (const auto & c : cases)
	{
		for (std::size_t m = 0; m < kModes.size(); ++m)
		{
			volatile double base	 = c.base;
			volatile double exponent = c.exponent;
			std::fesetround(kModes[m]);
			const double got = ccm::_internal::gen::pow_gen<double>(base, exponent);
			std::fesetround(saved);
			SCOPED_TRACE(kNames[m]);
			SCOPED_TRACE(c.base);
			SCOPED_TRACE(c.exponent);
			EXPECT_EQ(bit_cast<std::uint64_t>(got), bit_cast<std::uint64_t>(c.expected));
		}
	}
}

namespace
{
	template <typename T>
	void constant_operands_in_current_mode()
	{
		// Volatile inputs would hide constant folding and reuse across fesetround calls.
		constexpr T step  = std::numeric_limits<T>::epsilon();
		constexpr T above = T(1) + step;
		constexpr T below = T(1) - step / 2;
		const ccm::test::ScopedFenvEnvironment env;
		ASSERT_TRUE(env.active());

		for (const int mode : kModes)
		{
			SCOPED_TRACE(::testing::Message() << "precision=" << std::numeric_limits<T>::digits << " mode=" << mode);
			ASSERT_EQ(std::fesetround(mode), 0);
			const bool up	 = mode == FE_UPWARD;
			const auto check = [](auto operation, T expected)
			{
				ASSERT_TRUE(ccm::test::ClearFenvExceptions());
				volatile T result = operation();
				using namespace ccm::_internal::support::fenv;
				if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
				{
					EXPECT_EQ(ccm::test::CurrentFenvExceptions(), FE_INEXACT);
				}

				EXPECT_EQ(static_cast<T>(result), expected);
			};

			// Both roots fall just below a midpoint. The square and cube exceed their linear terms by less than half an ulp.
			check(
				[]
				{
					return ccm::sqrt(above);
				},
				up ? above : T(1));
			check(
				[]
				{
					return ccm::pow(below, T(0.5));
				},
				up ? T(1) : below);
			check(
				[]
				{
					return ccm::pow(above, T(2));
				},
				T(1) + (up ? 3 : 2) * step);
			check(
				[]
				{
					return ccm::pow(above, T(3));
				},
				T(1) + (up ? 4 : 3) * step);
			check(
				[]
				{
					return ccm::pow(above, T(-1));
				},
				up ? below : T(1) - step);
		}
	}
} // namespace

TEST(CcmathPowCorrectRounding, ConstantOperandsInCurrentMode)
{
	constant_operands_in_current_mode<float>();
	constant_operands_in_current_mode<double>();
}

TEST(CcmathPowCorrectRounding, FastPathAllModes)
{
	static_assert(
		[]() constexpr
		{
			using Bits = ccm::_internal::support::fp::FPBits<double>;

			for (const auto & c : kFastPathCases)
			{
				const double power = ccm::_internal::gen::pow_gen(Bits{c.base_bits}.get_val(), Bits{c.exp_bits}.get_val());
				if (Bits{power}.uintval() != c.expected[0])
				{
					return false;
				}
			}

			return true;
		}());

	const int saved = std::fegetround();

	for (const auto & c : kFastPathCases)
	{
		const double base = bit_cast<double>(c.base_bits);
		const double exp  = bit_cast<double>(c.exp_bits);

		for (std::size_t m = 0; m < kModes.size(); ++m)
		{
			std::fesetround(kModes[m]);
			const double got = ccm::_internal::gen::pow_gen<double>(base, exp);
			std::fesetround(saved);

			SCOPED_TRACE(kNames[m]);
			SCOPED_TRACE(c.base_bits);
			SCOPED_TRACE(c.exp_bits);
			EXPECT_EQ(bit_cast<std::uint64_t>(got), c.expected[m]);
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
		std::array<double, 4> expected; // Mode order: nearest / toward zero / upward / downward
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
			EXPECT_EQ(bit_cast<std::uint64_t>(got), bit_cast<std::uint64_t>(c.expected[m]));
			EXPECT_EQ(underflow, 0);
		}
	}

	std::fesetround(saved);
}

static_assert(ccm::_internal::gen::pow_gen<double>(-0x1.8652519a8b58ap+0, -239.0) == -0x1.7a6dd226e1be5p-146);
static_assert(ccm::_internal::gen::pow_gen<double>(-0x1.c8a7c01dee76ep+0, 327.0) == -0x1.05d3d0c963798p+273);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.0000000000001p+0, -0.25) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.0000000000001p+0, 0x1p+50) == 0x1.48b5e3c3e8186p+0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.1, -13.0) == -0x1.289dc777240b3p-2);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.1, -128.0) == 0x1.51b03d42021bep-18);
static_assert(ccm::_internal::gen::pow_gen<double>(1.1, 128.0) == 0x1.84250fae3130ap+17);
static_assert(ccm::_internal::gen::pow_gen<double>(3.0, 33.0) == 0x1.3bfefa65abb83p+52);
static_assert(ccm::_internal::gen::pow_gen<double>(3.0, 34.0) == 0x1.d9fe779881944p+53);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.ffffffcp+26, 3.0) == 0x1.ffffff4000001p+80);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.0000002p+27, 3.0) == 0x1.0000006000001p+81);
static_assert(ccm::_internal::gen::pow_gen<double>(1.1, -127.5) == 0x1.622bada3652c2p-18);
static_assert(ccm::_internal::gen::pow_gen<double>(1.1, 128.5) == 0x1.9716f497b34b0p+17);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.0000000000001p+0, 9.5) == 0x1.000000000000ap+0);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.0000000000001p+2, 9.5) == 0x1.000000000000ap+19);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.fffffffffffffp-1, -13.0) == 0x1.0000000000007p+0);
static_assert(ccm::_internal::gen::pow_gen<double>(2.0, -0.5) == 0x1.6a09e667f3bcdp-1);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.8p-1073, -0.5) == 0x1.279a74590331cp+536);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.fffffffffffffp+1023, -0.5) == 0x1p-512);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1p-1074, 0.5) == 0x1p-537);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.fffffffffffffp+1023, 0.5) == 0x1.fffffffffffffp+511);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.01fffffffffffp+0, 1.125) == 0x1.024047d62732ep+0);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.02p+0, 1.125) == 0x1.024047d62732fp+0);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1p-1074, -0.125) == 0x1.306fe0a31b715p+134);
static_assert(ccm::_internal::gen::pow_gen<double>(1.234, 512.0) == 0x1.3da7103784916p+155);
static_assert(ccm::_internal::gen::pow_gen<double>(1.007, 259.5) == 0x1.8722c4a711365p+2);

static_assert(ccm::_internal::gen::pow_gen<float>(1.234F, 1.237F) == 0x1.4c0b7ep+0F);
static_assert(ccm::_internal::gen::pow_gen<float>(0x1p-149F, 0.5F) == 0x1.6a09e6p-75F);
static_assert(ccm::_internal::gen::pow_gen<float>(-1.5F, 23.0F) == -0x1.5eb5eep+13F);
static_assert(ccm::_internal::gen::pow_gen<float>(1.75F, 24.0F) == 0x1.4c5728p+19F);
static_assert(ccm::_internal::gen::pow_gen<float>(1.25F, 129.0F / 128.0F) == 0x1.408efp+0F);

static_assert(ccm::pow(0x1.ffffffffffffap-1, -0x1.5555555555553p-3) == 0x1.0000000000001p+0);
static_assert(ccm::pow(2.0, 0x1.71547652b82fep-53) == 0x1.0000000000001p+0);

#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
static_assert(ccm::_internal::gen::pow_gen<float>(1.5F, -239.5F) == 0x1.dep-141F);
static_assert(ccm::_internal::support::fp::FPBits<float>{ccm::_internal::gen::pow_gen<float>(1.5F, 229.5F)}.is_inf());
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.fffffffffffffp-74, 14.0) == 0x0.ffffffffffff9p-1022);
static_assert(ccm::_internal::support::fp::FPBits<double>{ccm::_internal::gen::pow_gen<double>(-0x1p-215, 5.0)}.uintval() == 0x8000000000000000ULL);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.8p-214, 5.0) == 0x0.000000000007ap-1022);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.4p-213, 5.0) == 0x0.000000000061ap-1022);
#endif

static_assert(ccm::_internal::gen::pow_gen<double>(6561.0, 4.25) == 0x1.d9fe779881944p+53);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.fffffffffff8p-865, 0x1.08p+0) == 0x1.fffffffffff7cp-892);
static_assert(ccm::_internal::gen::pow_gen<double>(81.0, 0.75) == 27.0);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.ffffffffffff8p-1025, 0.875) == 0x1.ffffffffffff9p-897);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.dffdacfd96348p+2, 0x1.c7c22fc6a7cacp-1) == 0x1.80b0c24c55b08p+2);
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.2fa5bbc314beap+9, -0x1.ff35ee21c8094p-3) == 0x1.9d92d90f0fb6ap-3);

// This result is within 2.4e-7 ulp of a midpoint and needs the double-double fallback.
static_assert(ccm::_internal::gen::pow_gen<double>(0x1.311e58df94e6ep+5, -0x1.49b34d041de2ep+1) == 0x1.624c7c7f2c342p-14);

// Doubling these even exponents overflows binary64.
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, 0x1p1023) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, -0x1p1023) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, 0x1.fffffffffffffp1023) == 1.0);
static_assert(ccm::_internal::gen::pow_gen<double>(-1.0, -0x1.fffffffffffffp1023) == 1.0);
