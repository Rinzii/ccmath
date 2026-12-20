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

#include "../../predef/has_builtin.hpp" // IWYU pragma: keep
#include "../../predef/likely.hpp"
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../is_constant_evaluated.hpp"
#include "host_fenv.hpp"

#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
	#include "../../config/freestanding.hpp"

	#ifndef CCM_CONFIG_FREESTANDING
		#include <cstdio>
		#include <type_traits>
	#endif
	#include <cstdlib>
#endif

#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
	#include "../../math/accel/simd/rounding.hpp"
#endif

// CCM_CONSTEXPR_ROUNDING_MODE defaults to nearest, ties to even.

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fenv
{

#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
	template <typename... Args>
	[[noreturn]] inline void rounding_failure([[maybe_unused]] const char * operation, [[maybe_unused]] Args... inputs) noexcept
	{
	#ifndef CCM_CONFIG_FREESTANDING
		std::fprintf(stderr, "CCMath: rounding failure in %s", operation);
		if constexpr ((std::is_same_v<Args, int> && ...))
		{
			(std::fprintf(stderr, " %d", inputs), ...);
		}
		else
		{
			(std::fprintf(stderr, " %La", static_cast<long double>(inputs)), ...);
		}

		std::fputc('\n', stderr);
	#endif
		std::exit(EXIT_FAILURE);
	}
#endif

	[[nodiscard]] constexpr int checked_rounding_mode(int mode) noexcept
	{
#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
		if (mode != CCM_FE_TONEAREST && mode != CCM_FE_DOWNWARD && mode != CCM_FE_UPWARD && mode != CCM_FE_TOWARDZERO)
		{
			rounding_failure("get_rounding_mode", mode);
		}
#endif

		return mode;
	}

#if defined(CCM_CONSTEXPR_ROUNDING_MODE) && !defined(CCM_CONFIG_HAS_FENV)
	constexpr int configured_rounding_mode = []() -> int
	{
		enum fallback_rounding_mode
		{
	#ifndef FE_TONEAREST
			FE_TONEAREST = -1,
	#endif
	#ifndef FE_DOWNWARD
			FE_DOWNWARD = -2,
	#endif
	#ifndef FE_UPWARD
			FE_UPWARD = -3,
	#endif
	#ifndef FE_TOWARDZERO
			FE_TOWARDZERO = -4,
	#endif
		};

		switch (static_cast<int>(CCM_CONSTEXPR_ROUNDING_MODE))
		{
		case FE_TONEAREST : return CCM_FE_TONEAREST;
		case FE_DOWNWARD  : return CCM_FE_DOWNWARD;
		case FE_UPWARD	  : return CCM_FE_UPWARD;
		case FE_TOWARDZERO: return CCM_FE_TOWARDZERO;
		default			  : return checked_rounding_mode(CCM_CONSTEXPR_ROUNDING_MODE);
		}
	}();
#else
	#ifndef CCM_CONSTEXPR_ROUNDING_MODE
		#define CCM_CONSTEXPR_ROUNDING_MODE CCM_FE_TONEAREST
	#endif

	constexpr int configured_rounding_mode = checked_rounding_mode(CCM_CONSTEXPR_ROUNDING_MODE);
#endif

	constexpr int constant_eval_rounding_mode() noexcept
	{
		return configured_rounding_mode;
	}

	namespace internal
	{
#ifdef CCMATH_HAS_SIMD_ROUNDING_PROBE
		inline constexpr int modes_by_zero_mask[]{CCM_FE_TONEAREST, CCM_FE_DOWNWARD, CCM_FE_UPWARD, CCM_FE_TOWARDZERO};
#endif

		[[nodiscard]] inline int rt_get_rounding_mode() noexcept
		{
#if defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY) || !defined(CCM_CONFIG_HAS_FENV)
			return CCM_FE_TONEAREST;
#elif defined(CCMATH_HAS_SIMD_ROUNDING_PROBE)
			return modes_by_zero_mask[simd::rounding_zero_mask()];
#elif defined(CCMATH_HAS_SIMD_SSE2) && CCM_HAS_BUILTIN(__builtin_flt_rounds) && !defined(_WIN32)
			const int mode = __builtin_flt_rounds();
			if (CCM_LIKELY(mode == 1))
			{
				return CCM_FE_TONEAREST;
			}

			switch (mode)
			{
			case 0 : return CCM_FE_TOWARDZERO;
			case 2 : return CCM_FE_UPWARD;
			case 3 : return CCM_FE_DOWNWARD;
			default: return checked_rounding_mode(host::get_round());
			}
#else
			return checked_rounding_mode(host::get_round());
#endif
		}
	} // namespace internal

	[[nodiscard]] constexpr int get_rounding_mode() noexcept
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode();
		}

		return internal::rt_get_rounding_mode();
	}

	[[nodiscard]] constexpr bool rounding_mode_is_round_up() noexcept
	{
		return get_rounding_mode() == CCM_FE_UPWARD;
	}

	[[nodiscard]] constexpr bool rounding_mode_is_round_down() noexcept
	{
		return get_rounding_mode() == CCM_FE_DOWNWARD;
	}

	[[nodiscard]] constexpr bool rounding_mode_is_round_to_nearest() noexcept
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == CCM_FE_TONEAREST;
		}

#if defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY) || !defined(CCM_CONFIG_HAS_FENV)
		return true;
#elif defined(CCMATH_HAS_SIMD_ROUNDING_PROBE)
		return simd::rounds_to_nearest();
#elif defined(CCMATH_HAS_SIMD_SSE2) && CCM_HAS_BUILTIN(__builtin_flt_rounds) && !defined(_WIN32) && !defined(CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE)
		return __builtin_flt_rounds() == 1;
#else
		return internal::rt_get_rounding_mode() == CCM_FE_TONEAREST;
#endif
	}

	[[nodiscard]] constexpr bool rounding_mode_is_round_to_zero() noexcept
	{
		return get_rounding_mode() == CCM_FE_TOWARDZERO;
	}

} // namespace ccm::_internal::support::fenv

/// \endcond
