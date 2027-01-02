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
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/likely.hpp"
#include "../../predef/unlikely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/directional_rounding_utils.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../accel/scalar.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		enum class rounding_mode
		{
			eCurrent,
			eDownward,
			eUpward,
			eTowardZero,
			eToNearestFromZero
		};

		// The low F-e bits encode the fractional part. Adding the rounding bias before masking also handles carries into the exponent.
		template <rounding_mode Direction = rounding_mode::eCurrent, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T directional_round(T val, int mode = CCM_FE_TONEAREST) noexcept
		{
			using Bits		= FPBits<T>;
			using UInt		= typename Bits::storage_type;
			using Dir		= rounding_mode;
			constexpr int f = static_cast<int>(Bits::fraction_length);
			Bits bits(val);
			const int exponent	= bits.get_exponent();
			const bool negative = bits.is_neg();
			const bool away		= Direction == Dir::eCurrent ? mode == (negative ? CCM_FE_DOWNWARD : CCM_FE_UPWARD)
															 : (Direction == Dir::eDownward && negative) || (Direction == Dir::eUpward && !negative);
			if (static_cast<unsigned>(exponent) >= static_cast<unsigned>(f))
			{
				if (exponent >= f)
				{
					return bits.is_nan() ? nan_from_inputs(val) : val;
				}

				const bool one = Direction == Dir::eToNearestFromZero						? exponent == -1
								 : (Direction == Dir::eCurrent && mode == CCM_FE_TONEAREST) ? exponent == -1 && bits.get_mantissa() != 0
																							: away && bits != Bits::zero(bits.sign());
				return Bits((bits.uintval() & Bits::sign_mask) | (one ? Bits::one().uintval() : UInt(0))).get_val();
			}

			const int shift			= f - exponent;
			const UInt integer_step = UInt(1) << shift;
			const UInt mask			= integer_step - 1;
			UInt increment{};
			if constexpr (Direction == Dir::eToNearestFromZero)
			{
				increment = integer_step >> 1;
			}
			else if constexpr (Direction == Dir::eCurrent)
			{
				// At e = 0 the odd exponent bias supplies the implicit units bit.
				const UInt odd = (bits.uintval() >> shift) & 1U;
				increment	   = CCM_LIKELY(mode == CCM_FE_TONEAREST) ? (mask >> 1) + odd : (away ? mask : UInt(0));
			}
			else if constexpr (Direction != Dir::eTowardZero)
			{
				increment = (UInt(0) - UInt(away)) & mask;
			}

			if constexpr (get_fp_type<T>() == FPType::eBinary80)
			{
				const UInt rounded = (bits.magnitude_rank() + increment) & ~mask;
				bits.set_biased_exponent(rounded >> Bits::fraction_length);
				bits.set_mantissa(rounded);
				return bits.get_val();
			}
			else
			{
				return Bits((bits.uintval() + increment) & ~mask).get_val();
			}
		}
	} // namespace support::fp

	namespace rt
	{
		using support::fp::rounding_mode;

		template <class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr bool has_rounding_instruction(T num) noexcept
		{
			using Scalar = ScalarMath<T>;
			if constexpr (Scalar::use_rounding_intrinsics && !Scalar::has_native_rounding)
			{
				return Scalar::can_round(scalar_input(num));
			}

			return Scalar::has_native_rounding;
		}

		template <rounding_mode Direction, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T fixed_round(T num) noexcept
		{
			using Dir	 = rounding_mode;
			using Scalar = ScalarMath<T>;
			using Bits	 = support::fp::FPBits<T>;
#ifdef CCMATH_HAS_SCALAR_NEON64
			constexpr bool use_native = Scalar::use_rounding_intrinsics;
#else
			constexpr bool use_native = Scalar::use_rounding_intrinsics && Direction != Dir::eToNearestFromZero;
#endif
			if constexpr (use_native)
			{
				if (use_native_math())
				{
					// Hardware can flush subnormals to zero before ceil or floor.
					constexpr auto low = Direction == Dir::eTowardZero ? 0 : Bits::min_normal().uintval();
					if (CCM_LIKELY(Bits(num).abs().uintval() - low <= Bits::inf().uintval() - low) && has_rounding_instruction(num))
					{
						if constexpr (Direction == Dir::eTowardZero)
						{
							return Scalar::trunc(scalar_input(num));
						}
						else if constexpr (Direction == Dir::eDownward)
						{
							return Scalar::floor(scalar_input(num));
						}
						else if constexpr (Direction == Dir::eUpward)
						{
							return Scalar::ceil(scalar_input(num));
						}
						else
						{
							return Scalar::round(scalar_input(num));
						}
					}
				}
			}

			return support::fp::directional_round<Direction>(num);
		}

		template <bool Inexact, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T current_round(T num) noexcept
		{
			using Bits = support::fp::FPBits<T>;
#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
			using Scalar = ScalarMath<T>;
			if constexpr (Scalar::available && (Inexact || Scalar::has_native_rounding || Scalar::use_rounding_intrinsics))
			{
				if (use_native_math())
				{
					constexpr auto low = Bits::min_normal().uintval();
					if (CCM_LIKELY(Bits(num).abs().uintval() - low <= Bits::inf().uintval() - low))
					{
						if constexpr (Inexact)
						{
							return support::fp::round_in_current_mode<Scalar::rint>(scalar_input(num));
						}
						else if (has_rounding_instruction(num))
						{
							return support::fp::round_in_current_mode<Scalar::nearbyint>(scalar_input(num));
						}
					}
				}
			}
#endif
			const T result = support::fp::directional_round(num, support::fenv::get_rounding_mode());
			if constexpr (Inexact)
			{
				if (!support::is_constant_evaluated() && Bits(num).is_finite() && Bits(result).uintval() != Bits(num).uintval())
				{
					support::fenv::raise_inexact_if_required();
				}
			}

			return result;
		}
	} // namespace rt

CCM_END_INTERNAL_NAMESPACE

/// \endcond
