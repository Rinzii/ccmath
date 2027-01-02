/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code was borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../config/abi.hpp"
#include "../cpp/cstdint.hpp"
#include "../cpp/type_traits.hpp"
#include "../predef/unlikely.hpp"
#include "../support/fenv/fenv_support.hpp"
#include "../support/fenv/host_fenv.hpp"
#include "../support/fenv/rounding_mode.hpp"
#include "../support/fp/directional_rounding_utils.hpp"
#include "../support/fp/fp_bits.hpp"
#include "../support/unreachable.hpp"
#include "big_int.hpp"
#include "sign.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		// Return +1 to increase the magnitude, -1 to truncate, or 0 for an exact shift.
		template <cpp::size_t Bits>
		constexpr int rounding_direction(const UInt<Bits> & value, cpp::size_t rshift, Sign logical_sign)
		{
			if (rshift == 0 || (rshift < Bits && (value << (Bits - rshift)) == 0) || (rshift >= Bits && value == 0))
			{
				return 0;
			}

			switch (support::fenv::get_rounding_mode())
			{
			case CCM_FE_TONEAREST:
				if (rshift > 0 && rshift <= Bits && value.get_bit(rshift - 1))
				{
					const bool round_bit = rshift < Bits ? value.get_bit(rshift) : false;
					return round_bit || (rshift > 1 && (value << (Bits - rshift + 1)) != 0) ? +1 : -1;
				}

				return -1;
			case CCM_FE_TOWARDZERO: return -1;
			case CCM_FE_DOWNWARD  : return logical_sign.is_neg() ? +1 : -1;
			case CCM_FE_UPWARD	  : return logical_sign.is_pos() ? +1 : -1;
			default				  : support::unreachable();
			}
		}

		/**
		 * \ingroup types
		 * \brief Represents a signed mantissa times 2^exponent, with the top bit set for normalized nonzero values.
		 */
		template <cpp::size_t Bits>
		struct DyadicFloat
		{
			using mantissa_type = UInt<Bits>;
			using MantissaType	= mantissa_type;

			Sign sign			   = Sign::POS;
			int exponent		   = 0;
			mantissa_type mantissa = mantissa_type(0);

			constexpr DyadicFloat() = default;

			template <typename T, cpp::enable_if_t<cpp::is_floating_point_v<T>, int> = 0>
			constexpr DyadicFloat(T x) // NOLINT(google-explicit-constructor)
			{
				static_assert(support::fp::FPBits<T>::fraction_length < Bits);
				support::fp::FPBits<T> x_bits(x);
				sign	 = x_bits.sign();
				exponent = x_bits.get_explicit_exponent() - support::fp::FPBits<T>::fraction_length;
				mantissa = mantissa_type(x_bits.get_explicit_mantissa());
				normalize();
			}

			constexpr DyadicFloat(Sign s, int e, const mantissa_type & m) : sign(s), exponent(e), mantissa(m)
			{
				normalize();
			}

			constexpr DyadicFloat & normalize()
			{
				if (!mantissa.is_zero())
				{
					const int shift_length = support::countl_zero(mantissa);
					exponent -= shift_length;
					mantissa <<= static_cast<cpp::size_t>(shift_length);
				}

				return *this;
			}

			constexpr DyadicFloat & shift_left(unsigned shift_length)
			{
				if (shift_length < Bits)
				{
					exponent -= static_cast<int>(shift_length);
					mantissa <<= shift_length;
				}
				else
				{
					exponent = 0;
					mantissa = mantissa_type(0);
				}

				return *this;
			}

			constexpr DyadicFloat & shift_right(unsigned shift_length)
			{
				if (shift_length < Bits)
				{
					exponent += static_cast<int>(shift_length);
					mantissa >>= shift_length;
				}
				else
				{
					exponent = 0;
					mantissa = mantissa_type(0);
				}

				return *this;
			}

			[[nodiscard]] constexpr int get_unbiased_exponent() const
			{
				return exponent + static_cast<int>(Bits - 1);
			}

			template <cpp::size_t InputBits>
			static constexpr DyadicFloat round(Sign result_sign, int result_exponent, const UInt<InputBits> & input_mantissa, cpp::size_t rshift)
			{
				mantissa_type result_mantissa = rshift < InputBits ? mantissa_type(input_mantissa >> rshift) : mantissa_type(0);
				if (rounding_direction(input_mantissa, rshift, result_sign) > 0)
				{
					++result_mantissa;
					if (result_mantissa.is_zero())
					{
						result_mantissa.set_bit(Bits - 1);
						++result_exponent;
					}
				}

				return DyadicFloat(result_sign, result_exponent, result_mantissa);
			}

			template <typename T, bool ShouldSignalExceptions, typename FPBits = support::fp::FPBits<T>, bool TininessBefore = false>
			constexpr cpp::enable_if_t<cpp::is_floating_point_v<T> && (FPBits::fraction_length < Bits), T> generic_as() const
			{
				using StorageType = typename FPBits::storage_type;

				constexpr int EXTRA_FRACTION_LEN = static_cast<int>(Bits - 1 - FPBits::fraction_length);

				if (mantissa.is_zero())
				{
					return FPBits::zero(sign).get_val();
				}

				const int unbiased_exp = get_unbiased_exponent();

				if (unbiased_exp + FPBits::exponent_bias >= FPBits::max_biased_exponent)
				{
					if constexpr (ShouldSignalExceptions)
					{
						support::fenv::report_error(ERANGE, CCM_FE_OVERFLOW | CCM_FE_INEXACT);
					}

					switch (support::fenv::get_rounding_mode())
					{
					case CCM_FE_TONEAREST : return FPBits::inf(sign).get_val();
					case CCM_FE_TOWARDZERO: return FPBits::max_normal(sign).get_val();
					case CCM_FE_DOWNWARD:
						if (sign.is_pos())
						{
							return FPBits::max_normal(Sign::POS).get_val();
						}

						return FPBits::inf(Sign::NEG).get_val();
					case CCM_FE_UPWARD:
						if (sign.is_neg())
						{
							return FPBits::max_normal(Sign::NEG).get_val();
						}

						return FPBits::inf(Sign::POS).get_val();
					default: support::unreachable();
					}
				}

				StorageType out_biased_exp = 0;
				StorageType out_mantissa   = 0;
				bool round				   = false;
				bool sticky				   = false;
				bool unbounded_round_bit   = false;

				if (unbiased_exp < -FPBits::exponent_bias - FPBits::fraction_length)
				{
					sticky = true;
				}
				else if (unbiased_exp == -FPBits::exponent_bias - FPBits::fraction_length)
				{
					round							= true;
					const mantissa_type sticky_mask = (mantissa_type(1) << (Bits - 1)) - 1;
					sticky							= (mantissa & sticky_mask) != 0;
				}
				else
				{
					int extra_fraction_len = EXTRA_FRACTION_LEN;

					if (unbiased_exp < 1 - FPBits::exponent_bias)
					{
						unbounded_round_bit = EXTRA_FRACTION_LEN > 0 && mantissa.get_bit(static_cast<cpp::size_t>(EXTRA_FRACTION_LEN - 1));
						extra_fraction_len += 1 - FPBits::exponent_bias - unbiased_exp;
					}
					else
					{
						out_biased_exp = static_cast<StorageType>(unbiased_exp + FPBits::exponent_bias);
					}

					const mantissa_type round_mask	= mantissa_type(1) << static_cast<cpp::size_t>(extra_fraction_len - 1);
					round							= (mantissa & round_mask) != 0;
					const mantissa_type sticky_mask = round_mask - 1;
					sticky							= (mantissa & sticky_mask) != 0;

					out_mantissa = static_cast<StorageType>(mantissa >> static_cast<cpp::size_t>(extra_fraction_len));
				}

				const auto truncated = FPBits::create_value(sign, out_biased_exp, out_mantissa);
				return support::fp::round_significand<ShouldSignalExceptions, TininessBefore>(truncated, round, sticky, unbounded_round_bit);
			}

			template <typename T, bool ShouldSignalExceptions,
					  typename = cpp::enable_if_t<cpp::is_floating_point_v<T> && (support::fp::FPBits<T>::fraction_length < Bits), void>>
			constexpr T fast_as() const
			{
				if (CCM_UNLIKELY(mantissa.is_zero()))
				{
					return support::fp::FPBits<T>::zero(sign).get_val();
				}

				// Assume that it is normalized, and output is also normal.
				constexpr cpp::uint32_t precision	  = support::fp::FPBits<T>::fraction_length + 1;
				using output_bits_t					  = typename support::fp::FPBits<T>::storage_type;
				constexpr output_bits_t implicit_mask = support::fp::FPBits<T>::significand_mask - support::fp::FPBits<T>::fraction_mask;

				int exp_hi = exponent + static_cast<int>((Bits - 1) + support::fp::FPBits<T>::exponent_bias);

				if (CCM_UNLIKELY(exp_hi > 2 * support::fp::FPBits<T>::exponent_bias))
				{
					// Results overflow.
					T d_hi = support::fp::FPBits<T>::create_value(sign, 2 * support::fp::FPBits<T>::exponent_bias, implicit_mask).get_val();

					// Keep the overflow at runtime so directed rounding can return the largest finite value.
					volatile T two = static_cast<T>(2.0);
					T r			   = two * d_hi;

					// TODO(IanP): Check FE_OVERFLOW and ERANGE on MSVC when overflow rounds to the largest finite value.
					if constexpr (ShouldSignalExceptions)
					{
						if (support::fp::FPBits<T>(r).is_inf())
						{
							support::fenv::set_errno_if_required(ERANGE);
						}
					}

					return r;
				}

				bool denorm			= false;
				cpp::uint32_t shift = Bits - precision;
				if (CCM_UNLIKELY(exp_hi <= 0))
				{
					// Output is denormal.
					denorm = true;
					shift  = (Bits - precision) + static_cast<cpp::uint32_t>(1 - exp_hi);

					exp_hi = support::fp::FPBits<T>::exponent_bias;
				}

				int exp_lo = exp_hi - static_cast<int>(precision) - 1;

				mantissa_type m_hi = shift >= mantissa_type::BITS ? mantissa_type(0) : mantissa >> shift;

				T d_hi = support::fp::FPBits<T>::create_value(sign,
															  static_cast<output_bits_t>(exp_hi),
															  (static_cast<output_bits_t>(m_hi) & support::fp::FPBits<T>::significand_mask) | implicit_mask)
							 .get_val();

				mantissa_type round_mask  = (shift - 1) >= mantissa_type::BITS ? mantissa_type(0) : mantissa_type(1) << (shift - 1);
				mantissa_type sticky_mask = round_mask - mantissa_type(1);

				const bool round_bit  = !(mantissa & round_mask).is_zero();
				const bool sticky_bit = !(mantissa & sticky_mask).is_zero();
				int round_and_sticky  = (static_cast<int>(round_bit) * 2) + static_cast<int>(sticky_bit);

				T d_lo{}; // GCC will lose its mind if {} is not used here.

				if (CCM_UNLIKELY(exp_lo <= 0))
				{
					// d_lo is denormal, but the output is normal.
					int scale_up_exponent = 1 - exp_lo;
					T scale_up_factor	  = support::fp::FPBits<T>::create_value(
												Sign::POS, static_cast<output_bits_t>(support::fp::FPBits<T>::exponent_bias + scale_up_exponent), implicit_mask)
												.get_val();
					T scale_down_factor	  = support::fp::FPBits<T>::create_value(
												Sign::POS, static_cast<output_bits_t>(support::fp::FPBits<T>::exponent_bias - scale_up_exponent), implicit_mask)
												.get_val();

					d_lo = support::fp::FPBits<T>::create_value(sign, static_cast<output_bits_t>(exp_lo + scale_up_exponent), implicit_mask).get_val();

					return (d_lo * static_cast<T>(round_and_sticky) + d_hi * scale_up_factor) * scale_down_factor;
				}

				d_lo = support::fp::FPBits<T>::create_value(sign, static_cast<output_bits_t>(exp_lo), implicit_mask).get_val();

				// Still correct without FMA instructions if d_lo is not underflow.
				T r = d_lo * static_cast<T>(round_and_sticky) + d_hi;

				if (CCM_UNLIKELY(denorm))
				{
					// Undo the exponent adjustment without losing a carry into the normal range.
					auto clear_exp		 = static_cast<output_bits_t>(output_bits_t(exp_hi) << support::fp::FPBits<T>::significand_length);
					output_bits_t r_bits = support::fp::FPBits<T>(r).uintval() - clear_exp;

					if (!(r_bits & support::fp::FPBits<T>::exponent_mask))
					{
						// Clear the explicit integer bit for an x87 subnormal.
						r_bits -= implicit_mask;

						// TODO(IanP): Check whether the target detects tininess before rounding. This path checks after rounding.
						if constexpr (ShouldSignalExceptions)
						{
							if (round_and_sticky != 0)
							{
								support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW);
							}
						}
					}

					return support::fp::FPBits<T>(r_bits).get_val();
				}

				return r;
			}

			template <typename T, bool ShouldSignalExceptions,
					  typename = cpp::enable_if_t<cpp::is_floating_point_v<T> && (support::fp::FPBits<T>::fraction_length < Bits), void>>
			constexpr T as() const
			{
				return fast_as<T, ShouldSignalExceptions>();
			}

			template <typename T, typename = cpp::enable_if_t<cpp::is_floating_point_v<T>>,
					  typename = cpp::enable_if_t<(support::fp::FPBits<T>::fraction_length < Bits)>>
			explicit constexpr operator T() const
			{
				return as<T, false>();
			}

			constexpr mantissa_type as_mantissa_type() const
			{
				if (mantissa.is_zero())
				{
					return 0;
				}

				mantissa_type new_mant = mantissa;
				if (exponent > 0)
				{
					const auto shift = static_cast<cpp::size_t>(exponent);
					new_mant		 = shift < Bits ? mantissa << shift : mantissa_type(0);
				}
				else
				{
					const cpp::size_t shift = static_cast<cpp::size_t>(-static_cast<cpp::int64_t>(exponent));
					new_mant				= shift < Bits ? mantissa >> shift : mantissa_type(0);
				}

				if (sign.is_neg())
				{
					new_mant = (~new_mant) + 1;
				}

				return new_mant;
			}

			constexpr mantissa_type as_mantissa_type_rounded(int * round_dir_out = nullptr) const
			{
				int round_dir = 0;
				mantissa_type new_mant;
				if (mantissa.is_zero())
				{
					new_mant = 0;
				}
				else
				{
					new_mant = mantissa;
					if (exponent > 0)
					{
						const auto shift = static_cast<cpp::size_t>(exponent);
						new_mant		 = shift < Bits ? mantissa << shift : mantissa_type(0);
					}
					else if (exponent < 0)
					{
						const cpp::size_t shift = static_cast<cpp::size_t>(-static_cast<cpp::int64_t>(exponent));
						if (shift >= Bits)
						{
							new_mant = 0;
						}
						else
						{
							new_mant >>= shift;
						}

						round_dir = rounding_direction(mantissa, shift, sign);
						if (round_dir > 0)
						{
							++new_mant;
						}
					}

					if (sign.is_neg())
					{
						new_mant = (~new_mant) + 1;
					}
				}

				if (round_dir_out != nullptr)
				{
					*round_dir_out = round_dir;
				}

				return new_mant;
			}

			constexpr DyadicFloat operator-() const
			{
				return DyadicFloat(sign.is_neg() ? Sign::POS : Sign::NEG, exponent, mantissa);
			}
		};

		/**
		 * \brief Adds normalized operands with truncation during alignment, so cancellation can magnify the error.
		 */
		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> quick_add(DyadicFloat<Bits> a, DyadicFloat<Bits> b)
		{
			if (CCM_UNLIKELY(a.mantissa.is_zero()))
			{
				return b;
			}

			if (CCM_UNLIKELY(b.mantissa.is_zero()))
			{
				return a;
			}

			// Align exponents
			if (a.exponent != b.exponent)
			{
				const auto & larger = a.exponent > b.exponent ? a : b;
				auto & smaller		= a.exponent > b.exponent ? b : a;
				const auto shift	= static_cast<unsigned>(larger.exponent) - static_cast<unsigned>(smaller.exponent);
				if (shift >= Bits)
				{
					return larger;
				}

				smaller.shift_right(shift);
			}

			DyadicFloat<Bits> result;

			if (a.sign == b.sign)
			{
				// Addition
				result.sign		= a.sign;
				result.exponent = a.exponent;
				result.mantissa = a.mantissa;
				if (result.mantissa.add_overflow(b.mantissa))
				{
					// Mantissa addition overflow.
					result.shift_right(1);
					result.mantissa.val[DyadicFloat<Bits>::mantissa_type::WORD_COUNT - 1] |=
						(typename DyadicFloat<Bits>::mantissa_type::word_type(1) << (DyadicFloat<Bits>::mantissa_type::WORD_SIZE - 1));
				}

				// The result is already normalized.
				return result;
			}

			// Subtraction
			if (a.mantissa >= b.mantissa)
			{
				result.sign		= a.sign;
				result.exponent = a.exponent;
				result.mantissa = a.mantissa - b.mantissa;
			}
			else
			{
				result.sign		= b.sign;
				result.exponent = b.exponent;
				result.mantissa = b.mantissa - a.mantissa;
			}

			return result.normalize();
		}

		/**
		 * \brief Approximates the product of normalized operands using the high words of the mantissa product.
		 */
		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> quick_mul(DyadicFloat<Bits> a, DyadicFloat<Bits> b)
		{
			DyadicFloat<Bits> result;
			result.sign		= (a.sign != b.sign) ? Sign::NEG : Sign::POS;
			result.exponent = a.exponent + b.exponent + static_cast<int>(Bits);

			if (!(a.mantissa.is_zero() || b.mantissa.is_zero()))
			{
				result.mantissa = a.mantissa.quick_mul_hi(b.mantissa);

				// A product of normalized mantissas needs at most one left shift.
				if (result.mantissa.val[DyadicFloat<Bits>::mantissa_type::WORD_COUNT - 1] >> (DyadicFloat<Bits>::mantissa_type::WORD_SIZE - 1) == 0)
				{
					result.shift_left(1);
				}
			}
			else
			{
				result.mantissa = static_cast<typename DyadicFloat<Bits>::mantissa_type>(0);
			}

			return result;
		}

		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> multiply_add(const DyadicFloat<Bits> & a, const DyadicFloat<Bits> & b, const DyadicFloat<Bits> & c)
		{
			return quick_add(c, quick_mul(a, b));
		}

		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> pow_n(DyadicFloat<Bits> a, cpp::uint32_t power)
		{
			DyadicFloat<Bits> result	= 1.0;
			DyadicFloat<Bits> cur_power = a;

			while (power > 0)
			{
				if ((power % 2) > 0)
				{
					result = quick_mul(result, cur_power);
				}

				power	  = power >> 1;
				cur_power = quick_mul(cur_power, cur_power);
			}

			return result;
		}

		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> mul_pow_2(DyadicFloat<Bits> a, cpp::int32_t pow_2)
		{
			DyadicFloat<Bits> result = a;
			result.exponent += pow_2;
			return result;
		}

		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> quick_sub(DyadicFloat<Bits> a, DyadicFloat<Bits> b)
		{
			return quick_add(a, -b);
		}

		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> rounded_mul(const DyadicFloat<Bits> & a, const DyadicFloat<Bits> & b)
		{
			using DblMant			   = UInt<(2 * Bits)>;
			const Sign result_sign	   = (a.sign != b.sign) ? Sign::NEG : Sign::POS;
			int result_exponent		   = a.exponent + b.exponent + static_cast<int>(Bits);
			const DblMant product	   = DblMant(a.mantissa) * DblMant(b.mantissa);
			DblMant normalized_product = product;
			if (!normalized_product.get_bit((2 * Bits) - 1))
			{
				normalized_product <<= 1;
				--result_exponent;
			}

			return DyadicFloat<Bits>::round(result_sign, result_exponent, normalized_product, Bits);
		}

		template <cpp::size_t Bits, cpp::size_t StartBits = 32>
		constexpr DyadicFloat<Bits> approx_reciprocal(const DyadicFloat<Bits> & a)
		{
			DyadicFloat<Bits> x(Sign::POS,
								-32 - a.exponent - static_cast<int>(Bits),
								static_cast<cpp::uint64_t>(0xFFFFFFFFFFFFFFFFULL) / static_cast<cpp::uint64_t>(a.mantissa >> (Bits - StartBits)));
			const DyadicFloat<Bits> two(Sign::POS, 1, 1);

			cpp::size_t ok_bits = StartBits - 1;

			while (ok_bits < Bits)
			{
				x		= quick_mul(x, quick_sub(two, quick_mul(a, x)));
				ok_bits = (2 * ok_bits) - 1;
			}

			return x;
		}

		template <cpp::size_t Bits>
		constexpr DyadicFloat<Bits> rounded_div(const DyadicFloat<Bits> & af, const DyadicFloat<Bits> & bf)
		{
			using WideMant					 = UInt<(Bits * 2) + 64>;
			constexpr cpp::size_t guard_bits = 64;
			const Sign result_sign			 = (af.sign != bf.sign) ? Sign::NEG : Sign::POS;

			if (af.mantissa.is_zero())
			{
				return DyadicFloat<Bits>(result_sign, 0, typename DyadicFloat<Bits>::mantissa_type(0));
			}

			const bool quotient_in_unit_interval = af.mantissa < bf.mantissa;
			const int result_exponent			 = af.exponent - bf.exponent - static_cast<int>(Bits) + (quotient_in_unit_interval ? 0 : 1);

			WideMant numerator = WideMant(af.mantissa);
			numerator <<= static_cast<cpp::size_t>(Bits - (quotient_in_unit_interval ? 0 : 1) + guard_bits);

			const WideMant denominator = WideMant(bf.mantissa);
			WideMant quotient		   = numerator / denominator;
			const WideMant remainder   = numerator % denominator;

			// A nonzero remainder sets the sticky bit below the guard bits.
			if (!remainder.is_zero())
			{
				quotient |= WideMant(1);
			}

			return DyadicFloat<Bits>::round(result_sign, result_exponent, quotient, guard_bits);
		}
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond
