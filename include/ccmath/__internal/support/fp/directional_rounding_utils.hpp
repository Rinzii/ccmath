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
#include "../../config/arch/targets/arm.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../predef/inline_asm.hpp"
#include "../../predef/likely.hpp"		 // IWYU pragma: keep
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"
#include "../fenv/fenv_support.hpp"
#include "../fenv/host_fenv.hpp"
#include "../fenv/rounding_mode.hpp"
#include "../is_constant_evaluated.hpp"
#include "fp_bits.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		/// Exact zero with sign per the current rounding mode (downward yields −0).
		template <typename T>
		constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> signed_zero_for_current_mode() noexcept
		{
			if (fenv::get_rounding_mode() == CCM_FE_DOWNWARD)
			{
				return T(-0.0);
			}

			return T(0.0);
		}

		template <typename T>
		[[nodiscard]] T rounding_barrier(T value) noexcept
		{
#ifdef CCM_ASM_FP_REGISTER
			if constexpr (sizeof(T) <= sizeof(double))
			{
				CCM_INLINE_ASM("" : CCM_ASM_FP_REGISTER(value)); // NOLINT(*-no-assembler)
				return value;
			}
	#ifdef CCM_HAS_X87_ASM
			else if constexpr (get_fp_type<T>() == FPType::eBinary80)
			{
				CCM_INLINE_ASM("" : "+t"(value)); // NOLINT(*-no-assembler)
				return value;
			}
	#endif
#endif

			volatile T observed = value;
			return observed;
		}

		template <auto Round, typename... Args>
		[[nodiscard]] auto round_in_current_mode(Args... operands) noexcept
		{
#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
			return Round(operands...);
#else
			return rounding_barrier(Round(rounding_barrier(operands)...));
#endif
		}

		template <typename T>
		inline constexpr bool tininess_before =
#ifdef CCM_TARGET_ARCH_ARM
			sizeof(T) <= sizeof(double) ||
#endif
			cpp::numeric_limits<T>::tinyness_before;

		template <bool ShouldSignalExceptions, bool TininessBefore, typename T>
		[[nodiscard]] constexpr T round_significand(FPBits<T> truncated, bool round_bit, bool sticky_bit, bool unbounded_round_bit) noexcept
		{
			if (!round_bit && !sticky_bit)
			{
				return truncated.get_val();
			}

			int mode			 = fenv::get_rounding_mode();
			const bool increment = mode == CCM_FE_TONEAREST ? round_bit && (sticky_bit || (truncated.uintval() & 1U) != 0)
															: mode == (truncated.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
			const auto rounded	 = increment ? truncated.step_magnitude(true) : truncated;
			if constexpr (ShouldSignalExceptions)
			{
				int excepts = CCM_FE_INEXACT;
				if (CCM_UNLIKELY(rounded.is_inf()))
				{
					fenv::set_errno_if_required(ERANGE);
					excepts |= CCM_FE_OVERFLOW;
				}
				else if (CCM_UNLIKELY(!truncated.is_normal()))
				{
					const bool normal = rounded.is_normal();
					if (!normal)
					{
						fenv::set_errno_if_required(ERANGE);
					}

					if constexpr (TininessBefore)
					{
						excepts |= CCM_FE_UNDERFLOW;
					}
					else if (!normal || !round_bit || !(mode == CCM_FE_TONEAREST ? unbounded_round_bit : sticky_bit))
					{
						excepts |= CCM_FE_UNDERFLOW;
					}
				}

				fenv::raise_except_if_required(excepts);
			}

			return rounded.get_val();
		}

		// Helper func to set results for exceptional cases.
		template <typename T>
		[[nodiscard]] constexpr T round_result_slightly_down(T value_rn)
		{
			if (is_constant_evaluated())
			{
				return value_rn;
			}

			return rounding_barrier(rounding_barrier(value_rn) - FPBits<T>::min_normal().get_val());
		}

		template <typename T>
		[[nodiscard]] constexpr T round_result_slightly_up(T value_rn)
		{
			if (is_constant_evaluated())
			{
				return value_rn;
			}

			return rounding_barrier(rounding_barrier(value_rn) + FPBits<T>::min_normal().get_val());
		}
	} // namespace support::fp

CCM_END_INTERNAL_NAMESPACE

/// \endcond
