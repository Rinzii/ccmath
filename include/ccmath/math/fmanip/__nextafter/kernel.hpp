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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/type_traits.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <class TFrom, class TTo, cpp::enable_if_t<support::traits::is_fp_no_wider_v<TFrom, TTo>, bool> = true>
		[[nodiscard]] constexpr TFrom nextafter_gen(TFrom from, TTo to) noexcept
		{

			support::fp::FPBits<TFrom> from_bits(from);
			support::fp::FPBits<TTo> const to_bits(to);
			if (from_bits.is_nan() || to_bits.is_nan())
			{
				return support::fp::nan_from_inputs(from, to);
			}

			// TTo must represent from exactly or distinct values can compare equal.
			if (static_cast<TTo>(from) == to)
			{
				return static_cast<TFrom>(to);
			}

			if (from != TFrom(0))
			{
				from_bits = from_bits.step_magnitude((static_cast<TTo>(from) < to) == from_bits.is_pos());
			}
			else
			{
				from_bits = support::fp::FPBits<TFrom>::min_subnormal(to_bits.sign());
			}

			if (from_bits.is_subnormal())
			{
				support::fenv::raise_except_if_required(CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
			}
			else if (from_bits.is_inf())
			{
				support::fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
			}

			return from_bits.get_val();
		}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80

		// NOLINTNEXTLINE(readability-function-cognitive-complexity) - x87 has an explicit integer bit.
		constexpr long double nextafter(long double from, long double to)
		{
			using FPBits_t = support::fp::FPBits<long double>;
			FPBits_t from_bits(from);
			const FPBits_t to_bits(to);
			if (from_bits.is_nan() || to_bits.is_nan())
			{
				return nextafter_gen(from, to);
			}

			if (from == to)
			{
				return to;
			}

			// Convert pseudo subnormal number to normal number.
			if (static_cast<int>(from_bits.get_implicit_bit()) == 1 && from_bits.is_subnormal())
			{
				from_bits.set_biased_exponent(1);
			}

			using Storage_t					  = FPBits_t::storage_type;
			constexpr Storage_t fraction_mask = FPBits_t::fraction_mask;

			if (from == 0.0L) // +/-0.0
			{
				from_bits = FPBits_t::min_subnormal(from > to ? types::Sign::NEG : types::Sign::POS);
			}
			else if (from < 0.0L)
			{
				if (to < from) // toward -Inf
				{
					if (from_bits == FPBits_t::max_subnormal(types::Sign::NEG))
					{
						// The x87 integer bit changes at the normal boundary.
						from_bits = FPBits_t::min_normal(types::Sign::NEG);
					}
					else if (from_bits.get_mantissa() == fraction_mask)
					{
						from_bits.set_mantissa(0);

						// The largest finite magnitude steps to infinity.
						from_bits.set_biased_exponent(from_bits.get_biased_exponent() + 1);
						if (from_bits.is_inf())
						{
							support::fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
						}

						return from_bits.get_val();
					}
					else
					{
						from_bits = FPBits_t(static_cast<Storage_t>(from_bits.uintval() + 1));
					}
				}
				else // toward +Inf
				{
					if (from_bits == FPBits_t::min_normal(types::Sign::NEG))
					{
						// The x87 integer bit changes at the normal boundary.
						from_bits = FPBits_t::max_subnormal(types::Sign::NEG);
					}
					else if (from_bits.get_mantissa() == 0)
					{
						from_bits.set_mantissa(fraction_mask);

						// Since we handle from == 0 separately, we can decrement the exponent and not worry about underflow.
						from_bits.set_biased_exponent(from_bits.get_biased_exponent() - 1);
						return from_bits.get_val();
					}
					else
					{
						from_bits = FPBits_t(static_cast<Storage_t>(from_bits.uintval() - 1));
					}
				}
			}
			else
			{
				if (to < from) // toward -Inf
				{
					if (from_bits == FPBits_t::min_normal(types::Sign::POS))
					{
						from_bits = FPBits_t::max_subnormal(types::Sign::POS);
					}
					else if (from_bits.get_mantissa() == 0)
					{
						from_bits.set_mantissa(fraction_mask);

						// Since we handle from == 0 separately, we can decrement the exponent and not worry about underflow.
						from_bits.set_biased_exponent(from_bits.get_biased_exponent() - 1);
						return from_bits.get_val();
					}
					else
					{
						from_bits = FPBits_t(static_cast<Storage_t>(from_bits.uintval() - 1));
					}
				}
				else // toward +Inf
				{
					if (from_bits == FPBits_t::max_subnormal(types::Sign::POS))
					{
						from_bits = FPBits_t::min_normal(types::Sign::POS);
					}
					else if (from_bits.get_mantissa() == fraction_mask)
					{
						from_bits.set_mantissa(0);

						// The largest finite magnitude steps to infinity.
						from_bits.set_biased_exponent(from_bits.get_biased_exponent() + 1);
						if (from_bits.is_inf())
						{
							support::fenv::raise_except_if_required(CCM_FE_OVERFLOW | CCM_FE_INEXACT);
						}

						return from_bits.get_val();
					}
					else
					{
						from_bits = FPBits_t(static_cast<Storage_t>(from_bits.uintval() + 1));
					}
				}
			}

			if (!from_bits.get_implicit_bit())
			{
				support::fenv::raise_except_if_required(CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
			}

			return from_bits.get_val();
		}
#endif

		template <typename T, typename U>
		constexpr T nextafter_with_errno(T from, U to)
		{
			if (!support::is_constant_evaluated())
			{
				return nextafter_gen(from, to);
			}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
			const T result = cpp::is_same_v<T, long double> ? static_cast<T>(nextafter(static_cast<long double>(from), to)) : nextafter_gen(from, to);
#else
			const T result = nextafter_gen(from, to);
#endif
			const support::fp::FPBits<T> bits(result);
			if ((bits.is_inf() || bits.is_subnormal()) && static_cast<U>(from) != to)
			{
				support::fenv::set_errno_if_required(ERANGE);
			}

			return result;
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
