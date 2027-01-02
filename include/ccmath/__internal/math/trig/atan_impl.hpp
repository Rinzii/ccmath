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

#include "../../../math/numbers.hpp"
#include "../../config/abi.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../math/accel/scalar.hpp"
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/likely.hpp"
#include "../../predef/unlikely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/directional_rounding_utils.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../support/multiply_add.hpp"
#include "../../types/int128_types.hpp"
#include "../../types/normalized_float.hpp"
#include "atan_table.hpp"
#include "inv_trig_data.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		namespace atan_detail
		{
			// Splitting pi/2 on the same grid as Cell::hi keeps the quadrant addition exact.
			struct Orientation
			{
				double sign;
				double full;
				double hi;
				double lo;

				constexpr Orientation(double s, double k) noexcept
					: sign(s),
					  full(k * 0x1.921fb54442d18p0),
					  hi(k * 0x1.921fb54443p0),
					  lo(k * (-0x1.73dcb3b399d74p-43))
				{}
			};

			// Index by sign(y), sign(x), and |y| > |x|.
			inline constexpr Orientation ROTATE[] = {
				{1, 0},
				{-1, 1},
				{-1, 2},
				{1, 1},
				{-1, 0},
				{1, -1},
				{1, -2},
				{-1, -1},
			};

			// Scale small products into the normal range before cancellation.
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr double quotient_tail(double num, double den, double q) noexcept
			{
				if (num < 0x1p-900)
				{
					// Clang can speculate num*2^512 and raise overflow for atan2(max, max).
					double scale = 0x1p512;
					if (!support::is_constant_evaluated())
					{
						scale = support::fp::rounding_barrier(scale);
					}

					num *= scale;
					den *= scale;
				}

				return support::product_residual(-q, den, num) / den;
			}

			// Index with 1+a but subtract the center from a to retain the low bits near zero.
			template <bool Small>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr double evaluate(double a, const Orientation & o, double correction = 0) noexcept
			{
				const auto word		 = static_cast<unsigned>(support::fp::FPBits<double>(a + 1.0).uintval() >> 32);
				const auto j		 = (word - 0x3ff00000U + 0x2000U) >> 14;
				const auto & cell	 = CELLS[j];
				const auto & p		 = cell.coeff;
				const double z		 = a - cell.center;
				const double z2		 = z * z;
				const double z4		 = z2 * z2;
				const double c0		 = p[0] + z * p[1];
				const double c1		 = p[2] + z * p[3];
				const double leading = cell.hi + cell.linear * a;
				if constexpr (Small)
				{
					const double poly  = (c0 + z2 * c1) + z4 * p[4];
					const double value = leading + (cell.lo + z * poly);
					return o.full + o.sign * value;
				}
				else
				{
					const double c2	  = p[4] + z * p[5];
					const double poly = (c0 + z2 * c1) + z4 * (c2 + z2 * p[6]);

					const double term	  = o.sign * leading;
					const double head	  = o.hi + term;
					const double residual = term - (head - o.hi);

					// Use the local slope to restore the low part of the quotient.
					const double tail = cell.lo + (z * poly + correction * (p[0] + cell.linear));
					return head + ((o.lo + residual) + o.sign * tail);
				}
			}

			// Divide the smaller magnitude by the larger one to avoid overflow.
			template <class T>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr T finite_angle(T y, T x) noexcept
			{
				using Bits			  = support::fp::FPBits<T>;
				constexpr bool single = cpp::numeric_limits<T>::digits == 24;
				const double a		  = static_cast<double>(Bits::abs_value(y));
				const double b		  = static_cast<double>(Bits::abs_value(x));
				const bool swap		  = a > b;
				double num			  = swap ? b : a;
				double den			  = swap ? a : b;
#if defined(CCMATH_HAS_SCALAR_SSE2)
				if (!support::is_constant_evaluated())
				{
					num = _mm_cvtsd_f64(_mm_min_sd(_mm_set_sd(a), _mm_set_sd(b)));
					den = _mm_cvtsd_f64(_mm_max_sd(_mm_set_sd(a), _mm_set_sd(b)));
				}
#endif
				const double ratio		 = num / den;
				constexpr unsigned shift = Bits::fraction_length + Bits::exponent_length;
				const auto sy			 = static_cast<unsigned>(Bits(y).uintval() >> shift);
				const auto sx			 = static_cast<unsigned>(Bits(x).uintval() >> shift);
				const auto & rot		 = ROTATE[(sy << 2) + (sx << 1) + static_cast<unsigned>(swap)];
				double correction		 = 0;
				if constexpr (!single)
				{
					if (CCM_UNLIKELY(!support::fenv::rounding_mode_is_round_to_nearest()))
					{
						correction = quotient_tail(num, den, ratio);
					}
				}

				return static_cast<T>(evaluate<single>(ratio, rot, correction));
			}

			template <typename T>
			[[nodiscard]] constexpr T tiny_angle(support::fp::FPBits<T> y, support::fp::FPBits<T> x) noexcept
			{
				using Bits			  = support::fp::FPBits<T>;
				using U				  = typename Bits::storage_type;
				using Wide			  = cpp::conditional_t<sizeof(T) == 4, cpp::uint64_t, types::uint128_t>;
				constexpr int minimum = 1 - Bits::exponent_bias;
				const auto num		  = types::NormalizedFloat<T>::from_finite_nonzero(y);
				const U den			  = x.get_explicit_mantissa();
				const int gap		  = num.exponent - x.get_exponent();
				const int exponent	  = gap - static_cast<int>(num.mantissa < den);
				const int binade	  = exponent < minimum ? minimum : exponent;
				const int shift		  = gap - binade + Bits::fraction_length;
				if (shift < -1)
				{
					return support::fp::underflow_result<T>(y.sign());
				}

				const Wide scaled = static_cast<Wide>(num.mantissa) << static_cast<unsigned>(shift + 2);
				const U quarters  = static_cast<U>((scaled - Wide{1}) / Wide{den});
				const U offset	  = static_cast<U>(binade - minimum) << Bits::fraction_length;
				Bits truncated(offset + (quarters >> 2));
				truncated.set_sign(y.sign());
				return support::fp::round_significand<true, support::fp::tininess_before<T>>(truncated, (quarters & 2U) != 0, true, (quarters & 1U) != 0);
			}

			template <typename T>
			[[nodiscard]] constexpr T extended_atan(T x) noexcept
			{
				const support::fp::FPBits<T> bits(x);
				constexpr T hi		= T(0x1.921fb54442p-1L);
				constexpr T lo		= T(0x1.a308d313198a2e03707344a40938p-42L);
				const T a			= bits.abs().get_val();
				const bool invert	= a > 1;
				const T unit		= bits.get_exponent() > cpp::numeric_limits<T>::digits + 2 ? T{0} : (invert ? T{1} / a : a);
				const bool centered = unit > T(0x1.a827999fcef32422cbec4d9baa55p-2L);
				const T r			= centered ? (unit - T{1}) / (unit + T{1}) : unit;
				const T tail =
					support::fp::FPBits<T>(r).get_exponent() < -(cpp::numeric_limits<T>::digits + 1) / 2 ? T{0} : inv_trig_data::inverse_tail<true>(r);
				const T k	 = centered ? T{1} : (invert ? T{2} : T{0});
				const T head = k * hi + (invert ? -r : r);
				const T corr = k * lo + (invert ? -tail : tail);
				return bits.is_neg() ? -head - corr : head + corr;
			}
		} // namespace atan_detail

		template <typename T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T atan_impl(T x) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			const Bits bits(x);
			constexpr bool single	 = cpp::numeric_limits<T>::digits == 24;
			constexpr unsigned shift = Bits::fraction_length + Bits::exponent_length;
			if constexpr (cpp::numeric_limits<T>::digits <= 53)
			{
				// Exclude signaling NaNs before widening to double.
				constexpr auto least = Bits(single ? T(0x1p-12) : T(0x1p-27)).uintval();
				const auto m		 = bits.abs().uintval();
				if (CCM_LIKELY(m - least <= Bits(T(7)).uintval() - least))
				{
					const auto key	  = static_cast<unsigned>(bits.uintval() >> shift) << 2;
					const double sign = atan_detail::ROTATE[key].sign;
					return static_cast<T>(atan_detail::evaluate<single>(static_cast<double>(Bits::abs_value(x)), atan_detail::Orientation(sign, 0)));
				}
			}

			if (CCM_UNLIKELY(bits.is_nan()))
			{
				return support::fp::nan_from_inputs(x);
			}

			if (bits.get_exponent() < -(cpp::numeric_limits<T>::digits + 1) / 2)
			{
				return support::fp::round_with_small_correction(x, bits.is_neg() ? types::Sign::POS : types::Sign::NEG);
			}

			if constexpr (cpp::numeric_limits<T>::digits > 53)
			{
				return atan_detail::extended_atan(x);
			}
			else
			{
				if (bits.get_exponent() > cpp::numeric_limits<T>::digits + 2)
				{
					return bits.is_neg() ? -numbers::pi_v<T> / 2 : numbers::pi_v<T> / 2;
				}

				const auto key = static_cast<unsigned>(bits.uintval() >> shift) << 2;
				const double a = static_cast<double>(Bits::abs_value(x));
				return static_cast<T>(atan_detail::evaluate<single>(1 / a, atan_detail::ROTATE[key + 1]));
			}
		}

		template <typename T>
		constexpr T atan2_impl(T y, T x) noexcept
		{
			using fp_bits_t = support::fp::FPBits<T>;

			const fp_bits_t y_bits(y);
			const fp_bits_t x_bits(x);
			if (CCM_UNLIKELY(y_bits.is_nan() || x_bits.is_nan()))
			{
				return support::fp::nan_from_inputs(y, x);
			}

			constexpr T pi	  = numbers::pi_v<T>;
			const T signed_pi = y_bits.is_neg() ? -pi : pi;

			// Comparing y to zero loses the sign on the branch cut.
			if (CCM_UNLIKELY(x_bits.is_inf()))
			{
				if (y_bits.is_inf())
				{
					return x_bits.is_neg() ? (T{3} * signed_pi) / T{4} : signed_pi / T{4};
				}

				return x_bits.is_neg() ? signed_pi : fp_bits_t::zero(y_bits.sign()).get_val();
			}

			if (CCM_UNLIKELY(y_bits.is_zero()))
			{
				return x_bits.is_neg() ? signed_pi : y;
			}

			if (CCM_UNLIKELY(x_bits.is_zero() || y_bits.is_inf()))
			{
				return signed_pi / T{2};
			}

			// The quotient can overflow or underflow even for a normal angle.
			const auto gap		= y_bits.get_exponent() - x_bits.get_exponent();
			constexpr int limit = cpp::numeric_limits<T>::digits + 2;
			if (gap > limit)
			{
				return signed_pi / T{2};
			}

			if (gap < -limit && x_bits.is_neg())
			{
				return signed_pi;
			}

			if constexpr (cpp::numeric_limits<T>::digits <= 53)
			{
				if (CCM_UNLIKELY(gap < -cpp::numeric_limits<T>::digits && !x_bits.is_neg()))
				{
					// At this exponent gap the cubic correction is less than half a spacing.
					return atan_detail::tiny_angle(y_bits, x_bits);
				}

				return atan_detail::finite_angle(y, x);
			}
			else
			{
				const T angle = atan_impl(y / x);
				if (x_bits.is_neg())
				{
					return angle + signed_pi;
				}

				if (CCM_UNLIKELY(fp_bits_t(angle).is_subnormal()))
				{
					support::fenv::set_errno_if_required(ERANGE);
				}

				return angle;
			}
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
