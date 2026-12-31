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

#include "../../config/abi.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace sincos_double_data
	{
		// MPI_NEAR splits the last word of -pi/8 for exact products near cancellation. See tools/proofs/math/trig/sincos.sollya.
		inline constexpr double MPI[3]		  = {-0x1.921fb544p-2, -0x1.0b4611a8p-36, 0x1.d9cceba3f91f2p-68};
		inline constexpr double MPI_NEAR[3]	  = {0x1.d9cceba0p-68, 0x1.fc8f8cbcp-99, -0x1.48127044533e6p-132};
		inline constexpr double EIGHT_OVER_PI = 0x1.45f306dc9c883p+1;

		// The PI32 rows split sin(k*pi/32) into the nearest binary64 value and its residual.
		struct Sample
		{
			double sin_hi, cos_hi, sin_lo, cos_lo;
		};

		struct Table
		{
			Sample values[64]{};

			constexpr Table()
			{
				constexpr double quadrant[17][2] = {{0, 0},
													{0x1.917a6bc29b42cp-4, -0x1.e2718d26ed688p-60},
													{0x1.8f8b83c69a60bp-3, -0x1.26d19b9ff8d82p-57},
													{0x1.294062ed59f06p-2, -0x1.5d28da2c4612dp-56},
													{0x1.87de2a6aea963p-2, -0x1.72cedd3d5a61p-57},
													{0x1.e2b5d3806f63bp-2, 0x1.e0d891d3c6841p-58},
													{0x1.1c73b39ae68c8p-1, 0x1.b25dd267f66p-55},
													{0x1.44cf325091dd6p-1, 0x1.8076a2cfdc6b3p-57},
													{0x1.6a09e667f3bcdp-1, -0x1.bdd3413b26456p-55},
													{0x1.8bc806b151741p-1, -0x1.2c5e12ed1336dp-55},
													{0x1.a9b66290ea1a3p-1, 0x1.9f630e8b6dac8p-60},
													{0x1.c38b2f180bdb1p-1, -0x1.6e0b1757c8d07p-56},
													{0x1.d906bcf328d46p-1, 0x1.457e610231ac2p-56},
													{0x1.e9f4156c62ddap-1, 0x1.760b1e2e3f81ep-55},
													{0x1.f6297cff75cbp-1, 0x1.562172a361fd3p-56},
													{0x1.fd88da3d12526p-1, -0x1.87df6378811c7p-55},
													{1.0, 0.0}};

				for (unsigned k = 0; k < 16; ++k)
				{
					const double s	= quadrant[k][0];
					const double c	= quadrant[16 - k][0];
					const double ds = quadrant[k][1];
					const double dc = quadrant[16 - k][1];
					values[k]		= {s, c, ds, dc};
					values[k + 16]	= {c, -s, dc, -ds};
					values[k + 32]	= {-s, -c, -ds, -dc};
					values[k + 48]	= {-c, s, -dc, ds};
				}
			}
		};

		alignas(64) inline constexpr Table SINCOS{};

		// The PAIR rows of tools/proofs/math/trig/sincosf.sollya give sin(r)/r and cos(r) in ascending powers of r*r.
		inline constexpr double SINCOSF_SMALL[2][4] = {
			{-0x1.5555555519863p-3, 0x1.1111107fbd9fdp-7, -0x1.a0184a84492ddp-13, 0x1.6fd31d6637c45p-19},
			{-0x1.fffffffeb7501p-2, 0x1.555553c5fb30ap-5, -0x1.6c146609a09ccp-10, 0x1.9d4b120cc5411p-16},
		};

		inline constexpr double SINCOSF_REDUCED[2][2] = {
			{-0x1.555555444868bp-3, 0x1.110b7ba64bea8p-7},
			{-0x1.ffffffc452ff5p-2, 0x1.554b8fe193207p-5},
		};

		// The constant term of each polynomial is one. The fit includes the index rounding error.
		inline constexpr double POLY[4][2] = {
			{-0x1.5555555555555p-3, -0.5},
			{0x1.111111110e491p-7, 0x1.55555555554a9p-5},
			{-0x1.a019ffdb89b76p-13, -0x1.6c16c161c4da9p-10},
			{0x1.71827e2159a6ep-19, 0x1.a013de2289563p-16},
		};

		// The wide fit covers |r| <= pi/4.
		inline constexpr long double WIDE_POLY[17][2] = {
			{-0x1.5555555555555555555555555555p-3L, -0x1p-1L},
			{0x1.1111111111111111111111111111p-7L, 0x1.5555555555555555555555555555p-5L},
			{-0x1.a01a01a01a01a01a01a01a01a01ap-13L, -0x1.6c16c16c16c16c16c16c16c16c17p-10L},
			{0x1.71de3a556c7338faac1c88e50017p-19L, 0x1.a01a01a01a01a01a01a01a01a01ap-16L},
			{-0x1.ae64567f544e38fe747e4b837dc7p-26L, -0x1.27e4fb7789f5c72ef016d3ea6679p-22L},
			{0x1.6124613a86d097ca38331d23af68p-33L, 0x1.1eed8eff8d897b544da987acfe85p-29L},
			{-0x1.ae7f3e733b81f11d8656b0ee8cbp-41L, -0x1.93974a8c07c9d20badf145dfa3e5p-37L},
			{0x1.952c77030ad4a6b2605197771bp-49L, 0x1.ae7f3e733b81f11d8656b0ee8cbp-45L},
			{-0x1.2f49b4681415724ca1ec3b7b9675p-57L, -0x1.6827863b97d977bb004886a2c2abp-53L},
			{0x1.71b8ef6dcf5718bef146fcee6e45p-66L, 0x1.e542ba402022507a9cad2bf8f0bbp-62L},
			{-0x1.761b413163819d97b8704dd7f628p-75L, -0x1.0ce396db7f8529450c90b7f338ecp-70L},
			{0x1.3f3ccdd165fa8d4e44a419776f11p-84L, 0x1.f2cf01972f577cca4b4067ca9d8ap-80L},
			{-0x1.d1ab1c2dccea320a9a18f15d4277p-94L, -0x1.88e85fc6a4e59a38f2050ba6b015p-89L},
			{0x1.259f98b4358ad7abe30e7766f129p-103L, 0x1.0a18a2635085d373c5c51c354a8dp-98L},
			{-0x1.434d2e783f5bc42e1ee46fa6bfc4p-113L, -0x1.3932c5047d60e60caded4c2989c5p-108L},
			{0x1.3981254dd0d51b5382cdffa97422p-123L, 0x1.434d2e783f5bc42e1ee46fa6bfc4p-118L},
			{-0x1.0dc59c716d91f2833c7f5a7e0624p-133L, -0x1.2710231c0fd7a13f8a2b4af9d6b7p-128L},
		};
	} // namespace sincos_double_data

CCM_END_INTERNAL_NAMESPACE

/// \endcond
