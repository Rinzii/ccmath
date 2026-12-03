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

#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"

#include <limits>

// Rounding mode assumed during constant evaluation. The C++ constant evaluator always performs
// floating-point arithmetic in round-to-nearest, ties-to-even, so ccmath assumes the same by
// default. Users who want ccmath's constexpr results to follow a directed rounding mode can define
// CCM_CONSTEXPR_ROUNDING_MODE to FE_UPWARD, FE_DOWNWARD, or FE_TOWARDZERO before including ccmath.

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fenv
{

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
		default			  : return CCM_CONSTEXPR_ROUNDING_MODE;
		}
	}();
#else
	#ifndef CCM_CONSTEXPR_ROUNDING_MODE
		#define CCM_CONSTEXPR_ROUNDING_MODE CCM_FE_TONEAREST
	#endif

	constexpr int configured_rounding_mode = CCM_CONSTEXPR_ROUNDING_MODE;
#endif

	constexpr int constant_eval_rounding_mode() noexcept
	{
		return configured_rounding_mode;
	}

	namespace internal
	{
		inline bool rt_rounding_mode_is_round_up()
		{
			return host::get_round() == CCM_FE_UPWARD;
		}

		inline bool rt_rounding_mode_is_round_down()
		{
			return host::get_round() == CCM_FE_DOWNWARD;
		}

		inline bool rt_rounding_mode_is_round_to_nearest()
		{
			return host::get_round() == CCM_FE_TONEAREST;
		}

		inline bool rt_rounding_mode_is_round_to_zero()
		{
			return host::get_round() == CCM_FE_TOWARDZERO;
		}

		inline int rt_get_rounding_mode()
		{
			return host::get_round();
		}
	} // namespace internal

	constexpr bool rounding_mode_is_round_up()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == CCM_FE_UPWARD;
		}

		return internal::rt_rounding_mode_is_round_up();
	}

	constexpr bool rounding_mode_is_round_down()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == CCM_FE_DOWNWARD;
		}

		return internal::rt_rounding_mode_is_round_down();
	}

	constexpr bool rounding_mode_is_round_to_nearest()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == CCM_FE_TONEAREST;
		}

		return internal::rt_rounding_mode_is_round_to_nearest();
	}

	constexpr bool rounding_mode_is_round_to_zero()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == CCM_FE_TOWARDZERO;
		}

		return internal::rt_rounding_mode_is_round_to_zero();
	}

	constexpr int get_rounding_mode()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode();
		}

		return internal::rt_get_rounding_mode();
	}

} // namespace ccm::_internal::support::fenv

/// \endcond
