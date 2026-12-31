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
#include "../../config/platform/check_platform_support.hpp"
#include "../../predef/unlikely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "frexp_impl.hpp"

#include <cerrno>
#include <climits>

#if defined(__GLIBC__) && !defined(__x86_64__) && !defined(__i386__) && !defined(__m68k__)
	#define CCMATH_ILOGB_NEG_MAX 1
#endif

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		// Keep ilogb return codes independent of include order.
#if defined(CCM_CONFIG_DETERMINISTIC)
		inline constexpr int fp_ilogb0	 = INT_MIN;
		inline constexpr int fp_ilogbnan = INT_MIN;
#elif defined(CCM_TARGET_PLATFORM_FREEBSD) || defined(CCM_TARGET_PLATFORM_OPENBSD) || defined(CCM_TARGET_PLATFORM_ANDROID) || defined(CCMATH_ILOGB_NEG_MAX)
		inline constexpr int fp_ilogb0	 = -INT_MAX;
		inline constexpr int fp_ilogbnan = INT_MAX;
#elif defined(CCM_TARGET_PLATFORM_WINDOWS) || defined(CCM_TARGET_PLATFORM_NETBSD) || (defined(__GLIBC__) && defined(__m68k__))
		inline constexpr int fp_ilogb0	 = INT_MIN;
		inline constexpr int fp_ilogbnan = INT_MAX;
#else
		inline constexpr int fp_ilogb0	 = INT_MIN;
		inline constexpr int fp_ilogbnan = INT_MIN;
#endif

		template <typename T>
		constexpr int ilogb_impl(T x) noexcept
		{
			using fp_bits_t = support::fp::FPBits<T>;

			fp_bits_t const bits(x);

			if (bits.is_normal())
			{
				return bits.get_exponent();
			}

			if (CCM_UNLIKELY(bits.is_nan()))
			{
				support::fenv::report_error(EDOM, CCM_FE_INVALID);
				return fp_ilogbnan;
			}

			if (CCM_UNLIKELY(bits.is_inf()))
			{
				support::fenv::report_error(EDOM, CCM_FE_INVALID);
				return INT_MAX;
			}

			if (CCM_UNLIKELY(bits.is_zero()))
			{
				support::fenv::report_error(EDOM, CCM_FE_INVALID);
				return fp_ilogb0;
			}

			return 1 - fp_bits_t::exponent_bias - subnormal_shift(bits);
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

#undef CCMATH_ILOGB_NEG_MAX

/// \endcond
