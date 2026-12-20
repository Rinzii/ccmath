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

#include "../../predef/unlikely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "frexp_impl.hpp"

#include <cerrno>
#include <climits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	constexpr int fp_ilogb0() noexcept
	{
#if defined(CCM_CONFIG_DETERMINISTIC)
		return INT_MIN;
#elif defined(FP_ILOGB0)
		return FP_ILOGB0;
#elif defined(__GLIBC__) && !(defined(__x86_64__) || defined(__i386__) || defined(__m68k__))
		// glibc uses -INT_MAX outside x86 and m68k (bits/fp-logb.h).
		return -INT_MAX;
#else
		return INT_MIN;
#endif
	}

	constexpr int fp_ilogbnan() noexcept
	{
#if defined(CCM_CONFIG_DETERMINISTIC)
		return INT_MIN;
#elif defined(FP_ILOGBNAN)
		return FP_ILOGBNAN;
#elif defined(_MSC_VER) || defined(__MINGW32__)
		return INT_MAX;
#elif defined(__GLIBC__) && !(defined(__x86_64__) || defined(__i386__))
		// glibc uses INT_MAX outside x86 (bits/fp-logb.h).
		return INT_MAX;
#else
		return INT_MIN;
#endif
	}

	template <typename T>
	constexpr int ilogb_impl(T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		fp_bits_t const bits(x);

		if (CCM_UNLIKELY(bits.is_nan()))
		{
			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return fp_ilogbnan();
		}

		if (CCM_UNLIKELY(bits.is_inf()))
		{
			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return INT_MAX;
		}

		if (CCM_UNLIKELY(bits.is_zero()))
		{
			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return fp_ilogb0();
		}

		int exp{};
		frexp_impl(x, exp);

		return exp - 1;
	}

} // namespace ccm::_internal::impl

/// \endcond
