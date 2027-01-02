/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Polynomial data adapted from LLVM-libc (libc/src/__support/math/inv_trigf_utils.h).

#pragma once

#include "../../config/abi.hpp"
#include "../../config/type_support.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace inv_trig_data
	{
		// Fit (asin(x)/x - 1)/z on z = x*x <= 1/4. See tools/proofs/math/asin_sinh.sollya.
		inline constexpr double k_asin_coeffs[] = {
			0x1.5555555555556p-3,
			0x1.3333333332da2p-4,
			0x1.6db6db6e48603p-5,
			0x1.f1c71c11dee9fp-6,
			0x1.6e8bb37521b14p-6,
			0x1.1c4d112cece24p-6,
			0x1.c9d30ac3e1c8cp-7,
			0x1.7801021f4444p-7,
			0x1.532a914e7bda1p-7,
			0x1.5e2915af78bd3p-8,
			0x1.2205421542aa8p-6,
			-0x1.f58c582b00214p-7,
			0x1.dc181d8828f9ap-6,
		};

		// The shorter binary32 fit uses binary64 arithmetic.
		inline constexpr double k_asinf_coeffs[] = {
			0x1.55555555555cap-3,
			0x1.33333332fd5bfp-4,
			0x1.6db6dbaf7f76dp-5,
			0x1.f1c6fd23a7f01p-6,
			0x1.6e8f721d1122ep-6,
			0x1.1c09dc6865395p-6,
			0x1.cfa0549c35f3dp-7,
			0x1.4fba699179f6fp-7,
			0x1.ff05490fb6159p-7,
			-0x1.d19f3be3f21d3p-8,
			0x1.cc5af55e32a2cp-6,
		};

		// The INV rows of tools/proofs/math/extended.sollya pair the asin and atan coefficients in ascending degree.
#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT128
		inline constexpr long double WIDE_INVERSE[][2] = {
			{0x1.5555555555555555555555555555p-3L, -0x1.5555555555555555555555555555p-2L},
			{0x1.333333333333333333333333338ap-4L, 0x1.999999999999999999999999999ap-3L},
			{0x1.6db6db6db6db6db6db6db6d84a23p-5L, -0x1.2492492492492492492492492492p-3L},
			{0x1.f1c71c71c71c71c71c71d2ba9624p-6L, 0x1.c71c71c71c71c71c71c71c71c7p-4L},
			{0x1.6e8ba2e8ba2e8ba2e8aebae3b96bp-6L, -0x1.745d1745d1745d1745d1745cedf6p-4L},
			{0x1.1c4ec4ec4ec4ec4ecbe3f00c80ffp-6L, 0x1.3b13b13b13b13b13b13b138c113dp-4L},
			{0x1.c999999999999993e13f17d4f992p-7L, -0x1.11111111111111111110fa8051fp-4L},
			{0x1.7a87878787878935e3ee978582a3p-7L, 0x1.e1e1e1e1e1e1e1e1e1ce40b6c013p-5L},
			{0x1.3fde50d79435869e1f3971a368a1p-7L, -0x1.af286bca1af286bc9b4e2534bdbcp-5L},
			{0x1.12ef3cf3cf4ce9484ab8818cc6e7p-7L, 0x1.8618618618618616c8801d61a674p-5L},
			{0x1.df3bd37a6b0d2e005cc9902c0dbfp-8L, -0x1.642c8590b21642777e2534d7b531p-5L},
			{0x1.a6863d711850fe2309a4e3f9fa4dp-8L, 0x1.47ae147ae147a13b61c0e805e1fbp-5L},
			{0x1.782dda08d0af0eb8f366a357fb89p-8L, -0x1.2f684bda12f4da87a126366f31d4p-5L},
			{0x1.51ba31479ac2be5e487ad613bad5p-8L, 0x1.1a7b9611a78bd3dc64d6d2570812p-5L},
			{0x1.316830c4b20932c93f0cbe53de22p-8L, -0x1.084210841cfb33cff1ba3540c87bp-5L},
			{0x1.15ef2acbc7b1acba8848a382f572p-8L, 0x1.f07c1f072768087ee12694a068dep-6L},
			{0x1.fca3ba8994e2f921a4e9a3e255c9p-9L, -0x1.d41d41ca6b6f919a8b13210d4796p-6L},
			{0x1.d43d4770fc59e79b64788f2bc59ap-9L, 0x1.bacf90c88e1a2e25a3759d52e317p-6L},
			{0x1.acfd2d807a2f3714e168cf4ee377p-9L, -0x1.a41a3bbccc5a20fd212d4ba66762p-6L},
			{0x1.a508ade916015a783a7d73521302p-9L, 0x1.8f9bdf86eb7cbfe4db2fdd96b3e5p-6L},
			{0x1.083a7cfa80e70740e338548a1f01p-9L, -0x1.7d041afb3e574ad747b528eaae7ep-6L},
			{0x1.a2f150e5e1247b897555bf3346e7p-8L, 0x1.6c09e8338d7c69e80fbd10556bc3p-6L},
			{-0x1.779f0bf35132368c1eb666148751p-7L, -0x1.5c4d6a30d0f9bd24113d8dbd43bbp-6L},
			{0x1.720ff3268843426f4817192b4fb8p-5L, 0x1.4cef4c524b252ad546efc0704fb3p-6L},
			{-0x1.aae34e27e90d182095defa3a2ff2p-4L, -0x1.3b751e797a292f4d9d337bd014abp-6L},
			{0x1.b0b2c02e239645ecc49187448ep-3L, 0x1.21e6bdd68ada719a23b8e977090dp-6L},
			{-0x1.3ffddf18cd5b7fc7004714cc748cp-2L, -0x1.ec9c056bd1784f7f458f28e6a1e6p-7L},
			{0x1.5ff727088080c0f4a91ff4e4f48ap-2L, 0x1.6284887128874930800e56b1e448p-7L},
			{-0x1.ecbefa3c1ea448ed7fc7e4009581p-3L, -0x1.73d19e2d559eeb62da67803c53e1p-8L},
			{0x1.6b27fb665f2b856eadd953bdcec1p-4L, 0x1.9c58bf60b9b69778447df7132fddp-10L},
		};
#else
		inline constexpr long double WIDE_INVERSE[][2] = {
			{0x1.5555555555555556p-3L, -0x1.5555555555555556p-2L},
			{0x1.333333333333329p-4L, 0x1.999999999999999ap-3L},
			{0x1.6db6db6db6dd50c2p-5L, -0x1.249249249249247cp-3L},
			{0x1.f1c71c71c4e7801ep-6L, 0x1.c71c71c71c71a11cp-4L},
			{0x1.6e8ba2e967ef3deap-6L, -0x1.745d1745d162e242p-4L},
			{0x1.1c4ec4cbec387956p-6L, 0x1.3b13b13b0ecf81bp-4L},
			{0x1.c999a18c3b833dd6p-7L, -0x1.111111102aadf482p-4L},
			{0x1.7a86da59befd71f8p-7L, 0x1.e1e1e1a6bf912cf2p-5L},
			{0x1.3fe8e3eb10967422p-7L, -0x1.af2866517af9a438p-5L},
			{0x1.12762664b137869cp-7L, 0x1.861801f3276e6dd6p-5L},
			{0x1.e74188794da00ed4p-8L, -0x1.6427a560e472b542p-5L},
			{0x1.740deb66766dc9b4p-8L, 0x1.477e307e4430c8dep-5L},
			{0x1.30e88520e258b1b4p-7L, -0x1.2e06f532890d21bep-5L},
			{-0x1.b95fcebaea731a82p-8L, 0x1.12e6acd944369f24p-5L},
			{0x1.066d21bf786019c6p-5L, -0x1.d3985b2857003088p-6L},
			{-0x1.24cac2473e60cbfp-5L, 0x1.4278bb8794ce388p-6L},
			{0x1.1657ca8025c2772cp-5L, -0x1.ffcb298f75b279a8p-8L},
		};
#endif

		template <bool Tangent, typename T>
		[[nodiscard]] constexpr T inverse_tail(T x) noexcept
		{
			const T z				= x * x;
			const auto & coeff		= WIDE_INVERSE;
			constexpr unsigned n	= sizeof(WIDE_INVERSE) / sizeof(WIDE_INVERSE[0]);
			constexpr unsigned lane = Tangent ? 1U : 0U;
			T p						= static_cast<T>(coeff[n - 1][lane]);

			for (unsigned i = n - 1; i > 0; --i)
			{
				p = static_cast<T>(coeff[i - 1][lane]) + z * p;
			}

			return x * z * p;
		}
	} // namespace inv_trig_data

CCM_END_INTERNAL_NAMESPACE

/// \endcond
