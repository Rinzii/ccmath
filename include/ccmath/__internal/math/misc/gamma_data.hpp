/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code were borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../config/abi.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl::data
	{
		// Fit Gamma(x + 2.875) with Sollya prec = 180 and fpminimax(g, 7, [|D...|], [-0.5, 0.5]) where g sums (hi[i] + lo[i])*x^i from the arrays below.
		inline constexpr double k_gamma_coeffs[8] = {0x1.c9a76b5ff79f6p+0,
													 0x1.8f27577379d63p+0,
													 0x1.0d11d74625ac5p+0,
													 0x1.e1f30239c864p-2,
													 0x1.8286bbf6e733ap-3,
													 0x1.e22b0d913a7e5p-5,
													 0x1.2d1760e82cd71p-6,
													 0x1.1530b97eea8d3p-8};

		inline constexpr double k_gamma_double_coeffs[32] = {
			0x1.c9a76be577123p+0,  0x1.8f2754ddcf90cp+0,   0x1.0d1191949418ap+0,  0x1.e1f42cf0ae65dp-2,	  0x1.82b358a3ae617p-3,	 0x1.e1f2b30cb1213p-5,
			0x1.240f6d3d6389bp-6,  0x1.1522ca0d75d02p-8,   0x1.1fd00825f0768p-10, 0x1.98088605fc5dap-13,  0x1.b3f4464718c12p-15, 0x1.49e295177a2a9p-18,
			0x1.4815453da85c2p-19, -0x1.4192c940ee4e5p-23, 0x1.6251e6a94b8aep-23, -0x1.5b905492b1090p-25, 0x1.1cb14912561a9p-26, -0x1.755cf57420248p-28,
			0x1.0a33bf9bd7ef4p-29, -0x1.6f9382d78cc08p-31, 0x1.00a1ae2419e29p-32, -0x1.64def3c1209a6p-34, 0x1.f0db9b8775a6ep-36, -0x1.59b2a96f37da2p-37,
			0x1.e108df50a453fp-39, -0x1.4eade4502a51fp-40, 0x1.d2baf5be3b775p-42, -0x1.44b5480467d9bp-43, 0x1.b48424a2f74d7p-45, -0x1.2fad67c2ecb26p-46,
			0x1.16b30b331f658p-47, -0x1.83c3a5c632675p-49};

		inline constexpr double k_gamma_double_coeffs_lo[32] = {
			-0x1.58baa4910955dp-55, -0x1.e952c6707a101p-58, -0x1.7649f30e26b03p-54, 0x1.8a32eb477ac07p-58,	-0x1.e1a402678111bp-57, -0x1.11b31f368e6ddp-60,
			0x1.28fdee1beb73cp-61,	0x1.0fd09d827225ep-63,	-0x1.9ff3f983b21afp-67, 0x1.7e2e1ff7505a5p-67,	-0x1.e16afdc45b1fcp-71, 0x1.4346da1abf9edp-75,
			0x1.1cdf671ad6f02p-74,	-0x1.c8e645ab1a51fp-77, 0x1.c0d7e6366baaep-80,	-0x1.3a77692230af8p-79, 0x1.4a5b4b7d846dep-83,	-0x1.4c0495426b49cp-82,
			0x1.13b2f0c7def3bp-85,	0x1.011b9996cf03dp-85,	-0x1.dc0b1ca4e593ap-86, -0x1.729227cd42fc6p-89, 0x1.09a5d70265abcp-91,	0x1.5489ea3fd9e0dp-92,
			-0x1.c36d86bfa8a3ep-95, 0x1.997190246acf9p-94,	0x1.60a9892d6bb91p-96,	0x1.50837efcad975p-97,	-0x1.4ff16792f1a99p-99, -0x1.6939dbc0e1f61p-101,
			0x1.f0a70618b5c69p-103, -0x1.23bf8f4f4ad3ap-103};

		inline constexpr double k_gamma_base = 0x1.7p+1;

		inline constexpr double k_tiny_a = 0x1.fa658c23b1578p-1;
		inline constexpr double k_tiny_b = 0x1.d0a118f324b63p-1;
		inline constexpr double k_tiny_c = 0x1.2788cfc6fb619p-1;
	} // namespace impl::data

CCM_END_INTERNAL_NAMESPACE

/// \endcond
