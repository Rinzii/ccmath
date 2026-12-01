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
#ifndef CCM_CONSTEXPR_ROUNDING_MODE
	#define CCM_CONSTEXPR_ROUNDING_MODE FE_TONEAREST
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fenv
{

	constexpr int constant_eval_rounding_mode() noexcept
	{
		return CCM_CONSTEXPR_ROUNDING_MODE;
	}

	namespace internal
	{
		inline bool rt_rounding_mode_is_round_up()
		{
			return host::get_round() == FE_UPWARD;
		}

		inline bool rt_rounding_mode_is_round_down()
		{
			return host::get_round() == FE_DOWNWARD;
		}

		inline bool rt_rounding_mode_is_round_to_nearest()
		{
			return host::get_round() == FE_TONEAREST;
		}

		inline bool rt_rounding_mode_is_round_to_zero()
		{
			return host::get_round() == FE_TOWARDZERO;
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
			return constant_eval_rounding_mode() == FE_UPWARD;
		}

		return internal::rt_rounding_mode_is_round_up();
	}

	constexpr bool rounding_mode_is_round_down()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == FE_DOWNWARD;
		}

		return internal::rt_rounding_mode_is_round_down();
	}

	constexpr bool rounding_mode_is_round_to_nearest()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == FE_TONEAREST;
		}

		return internal::rt_rounding_mode_is_round_to_nearest();
	}

	constexpr bool rounding_mode_is_round_to_zero()
	{
		if (is_constant_evaluated())
		{
			return constant_eval_rounding_mode() == FE_TOWARDZERO;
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
