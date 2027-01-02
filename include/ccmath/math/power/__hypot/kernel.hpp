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
#include "../../../__internal/config/arch/targets/arm.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/likely.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/big_int.hpp"
#include "../../../__internal/types/int128_types.hpp"
#include "../../../__internal/types/sign.hpp"
#include "../__sqrt/kernel.hpp"
#include "../__sqrt/policy.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		// Keep the fractional word so we don't lose a carry into the sum of squares.
		template <typename Wide, unsigned Width>
		struct SquaredLength
		{
			Wide sum{};
			Wide fraction{};
			bool sticky{};

			constexpr void add(Wide square, unsigned shift) noexcept
			{
				if (shift == 0)
				{
					sum += square;
					return;
				}

				Wide tail{};
				if (shift < Width)
				{
					sum += square >> shift;
					tail = square << (Width - shift);
				}
				else if (shift < 2 * Width)
				{
					tail   = square >> (shift - Width);
					sticky = sticky || (tail << (shift - Width)) != square;
				}
				else
				{
					sticky = sticky || square != 0;
					return;
				}

				fraction += tail;
				if (fraction < tail)
				{
					++sum;
				}
			}

			constexpr Wide root() noexcept
			{
				// The quotient estimate can exceed the integer root by at most one. See blockEstimate in Hypot.lean.
				const int n = support::bit_width(sum);
				if constexpr (Width > 64)
				{
					if (n > 64)
					{
						using Half		 = cpp::conditional_t<Width == 128, cpp::uint64_t, types::uint128_t>;
						const int k		 = n / 4;
						const Half top	 = static_cast<Half>(sum >> (2 * k));
						const Half upper = Half(1) << ((n - 2 * k + 1) / 2);
						const Half a	 = gen::internal::impl::integer_sqrt(top, upper);
						const Wide base	 = Wide(a) << k;
						const Half tail	 = static_cast<Half>((sum - base * base) >> (k + 1));
						Wide r			 = base + Wide(tail / a);
						Wide square		 = r * r;
						if (square > sum)
						{
							square -= (r << 1) - Wide(1);
							--r;
						}

						sum -= square;
						return r;
					}
				}

				const auto upper = cpp::uint64_t{1} << ((n + 1) / 2);
				const auto r	 = gen::internal::impl::integer_sqrt(static_cast<cpp::uint64_t>(sum), upper);
				sum -= Wide(r * r);
				return Wide(r);
			}
		};

		template <typename T>
		[[nodiscard]] constexpr T hypot_range(T x, T y, T z) noexcept
		{
			using Bits				 = support::fp::FPBits<T>;
			using Storage			 = typename Bits::storage_type;
			constexpr int fraction	 = Bits::fraction_length;
			constexpr int precision	 = fraction + 1;
			constexpr unsigned width = precision <= 24 ? 64 : precision <= 53 ? 128 : 256;
			using Wide				 = cpp::conditional_t<width == 64, cpp::uint64_t, cpp::conditional_t<width == 128, types::uint128_t, types::UInt<256>>>;
			static_assert(width >= 2 * precision + 4);
			Bits inputs[] = {Bits(x).abs(), Bits(y).abs(), Bits(z).abs()};
			for (auto bits : inputs)
			{
				if (bits.is_inf())
				{
					if (Bits(x).is_signaling_nan() || Bits(y).is_signaling_nan() || Bits(z).is_signaling_nan())
					{
						support::fenv::raise_except_if_required(CCM_FE_INVALID);
					}

					return Bits::inf().get_val();
				}
			}

			for (auto bits : inputs)
			{
				if (bits.is_nan())
				{
					return support::fp::nan_from_inputs(x, y, z);
				}
			}

			// Compare encodings so DAZ and FZ cannot discard a subnormal coordinate.
			for (int j = 1; j < 3; ++j)
			{
				if (inputs[j].uintval() > inputs[0].uintval())
				{
					const Bits tmp = inputs[j];
					inputs[j]	   = inputs[0];
					inputs[0]	   = tmp;
				}
			}

			if (inputs[1].is_zero() && inputs[2].is_zero())
			{
				return inputs[0].get_val();
			}

			int exponent = inputs[0].get_explicit_exponent();
			SquaredLength<Wide, width> acc{};
			for (auto v : inputs)
			{
				if (!v.is_zero())
				{
					const Wide m(v.get_explicit_mantissa());
					const auto shift = static_cast<unsigned>(2 * (exponent - v.get_explicit_exponent()));
					acc.add((m * m) << 2, shift);
				}
			}

			// Even for three equal inputs the leading exponent can only increase by one.
			bool sticky = acc.sticky || acc.fraction != 0;
			if (acc.sum >= (Wide(1) << (2 * precision + 2)))
			{
				sticky = sticky || (acc.sum & 3) != 0;
				acc.sum >>= 2;
				++exponent;
			}

			if (exponent > Bits::exponent_bias)
			{
				return support::fp::overflow_result<T>();
			}

			const auto twice	  = static_cast<Storage>(acc.root());
			constexpr Storage one = Storage(1) << fraction;
			Storage units		  = twice >> 1;
			const bool halfway	  = (twice & 1) != 0;
			const bool tail		  = sticky || acc.sum != 0;
			const bool inexact	  = halfway || tail;
			if (inexact)
			{
				// The tininess test uses half a subnormal ulp just below min_normal. Keep mode mutable to avoid trial constant evaluation.
				const bool subnormal = units < one;
				int mode			 = support::fenv::get_rounding_mode();
				if (mode == CCM_FE_UPWARD || (mode == CCM_FE_TONEAREST && halfway && (tail || (units & 1) != 0)))
				{
					++units;
				}

				if (subnormal)
				{
					if (units < one)
					{
						support::fenv::set_errno_if_required(ERANGE);
					}

#if defined(CCM_TARGET_ARCH_ARM)
					constexpr bool before = sizeof(T) <= sizeof(double) || cpp::numeric_limits<T>::tinyness_before;
#else
					constexpr bool before = cpp::numeric_limits<T>::tinyness_before;
#endif

					if (before || units < one || !halfway || (mode == CCM_FE_TONEAREST && acc.sum <= Wide(twice)))
					{
						support::fenv::raise_except_if_required(CCM_FE_UNDERFLOW);
					}
				}
			}

			if (units == (one << 1))
			{
				units = one;
				++exponent;
			}

			if (exponent > Bits::exponent_bias)
			{
				return support::fp::overflow_result<T>();
			}

			if (inexact)
			{
				support::fenv::raise_except_if_required(CCM_FE_INEXACT);
			}

			return Bits::create_value(types::Sign::POS, static_cast<Storage>(units < one ? 0 : exponent + Bits::exponent_bias), units).get_val();
		}
	} // namespace impl

	namespace gen
	{
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		constexpr T hypot_gen(T x, T y) noexcept
		{
			using Bits	  = support::fp::FPBits<T>;
			const auto a  = Bits(x).abs();
			const auto b  = Bits(y).abs();
			const auto hi = a.uintval() < b.uintval() ? b : a;
			const auto lo = a.uintval() < b.uintval() ? a : b;

			if (CCM_UNLIKELY(!hi.is_finite() || !lo.is_finite() || hi.get_biased_exponent() >= 2 * Bits::exponent_bias - 2))
			{
				return ccm::_internal::impl::hypot_range(x, y, T(0));
			}

			if (lo.is_zero())
			{
				return hi.get_val();
			}

			// For d >= ceil((p+2)/2), the relative increment is below 2^(-p-1) but still matters when rounding upward.
			constexpr int gap = (Bits::fraction_length + 4) / 2;
			if (hi.get_explicit_exponent() - lo.get_explicit_exponent() >= gap)
			{
				return support::fp::round_with_small_correction(hi.get_val(), types::Sign::POS);
			}

			if (CCM_UNLIKELY(lo.is_subnormal()))
			{
				return ccm::_internal::impl::hypot_range(x, y, T(0));
			}

			// Both scaled squares stay normal so rescaling the root introduces no further rounding.
			if constexpr (cpp::numeric_limits<T>::digits == 24)
			{
				// All binary32 normal inputs square exactly in binary64.
				const double a64 = x, b64 = y;
				const double sum = a64 * a64 + b64 * b64;
				return static_cast<T>(support::is_constant_evaluated() ? gen::sqrt_gen(sum) : rt::sqrt_unchecked(sum));
			}
			else
			{
				constexpr auto unit_exponent = static_cast<typename Bits::storage_type>(Bits::exponent_bias) << Bits::significand_length;
				const auto offset			 = (hi.uintval() & Bits::exponent_mask) - unit_exponent;
				const T sx					 = Bits(hi.uintval() - offset).get_val();
				const T sy					 = Bits(lo.uintval() - offset).get_val();
				const T sum					 = sx * sx + sy * sy;
				const T r					 = support::is_constant_evaluated() ? gen::sqrt_gen(sum) : rt::sqrt_unchecked(sum);
				return Bits(Bits(r).uintval() + offset).get_val();
			}
		}
	} // namespace gen

	namespace impl
	{
		template <typename T>
		constexpr T hypot3(T x, T y, T z) noexcept
		{
			using Bits	 = support::fp::FPBits<T>;
			const auto a = Bits(x).abs();
			const auto b = Bits(y).abs();
			const auto c = Bits(z).abs();

			// Rounding x*x before the root can move an axis length by one ulp.
			if (CCM_UNLIKELY(a.is_zero() || b.is_zero() || c.is_zero()))
			{
				if (a.is_zero())
				{
					return gen::hypot_gen(y, z);
				}

				return b.is_zero() ? gen::hypot_gen(x, z) : gen::hypot_gen(x, y);
			}

			const int ex	= a.get_explicit_exponent();
			const int ey	= b.get_explicit_exponent();
			const int ez	= c.get_explicit_exponent();
			const int large = ex > ey ? ex : ey;
			const int high	= large > ez ? large : ez;

			// A nested hypot can underflow or overflow before seeing the third coordinate.
			if (CCM_UNLIKELY(high <= 1 - Bits::exponent_bias || high >= Bits::exponent_bias - 2 || !a.is_finite() || !b.is_finite() || !c.is_finite() ||
							 a.is_subnormal() || b.is_subnormal() || c.is_subnormal()))
			{
				return hypot_range(x, y, z);
			}

			constexpr int lower = (1 - Bits::exponent_bias) / 2;
			constexpr int upper = (Bits::exponent_bias - 1) / 2;
			if (ex >= lower && ey >= lower && ez >= lower && high < upper)
			{
				const T sum = x * x + y * y + z * z;
				return support::is_constant_evaluated() ? gen::sqrt_gen(sum) : rt::sqrt_unchecked(sum);
			}

			// Tiny squares cannot reach half an ulp here but still affect an exact sum rounded upward.
			bool tiny		  = false;
			const auto square = [&](Bits v, int e)
			{
				if (high - e > Bits::fraction_length + 1)
				{
					tiny = true;
					return T(0);
				}

				const T scaled = ldexp_impl(v.get_val(), -high);
				return scaled * scaled;
			};

			const T xx = square(a, ex);
			const T yy = square(b, ey);
			const T zz = square(c, ez);
			T sum	   = xx + yy + zz;
			if (tiny)
			{
				sum = support::fp::round_with_small_correction(sum, types::Sign::POS);
			}

			const T root = support::is_constant_evaluated() ? gen::sqrt_gen(sum) : rt::sqrt_unchecked(sum);
			return ldexp_impl(root, high);
		}

		// These limits keep the smallest square normal and the sum of three squares finite.
		template <class T, class... Last>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T length(T x, T y, Last... z) noexcept
		{
			constexpr int digits = cpp::numeric_limits<T>::digits;
			if constexpr (digits <= 64 && !support::fp::deterministic_math)
			{
				constexpr unsigned radius = digits == 24 ? 32U : 128U;
				if (!support::is_constant_evaluated() && CCM_LIKELY(support::fp::regular_exponents<radius>(x, y, z...)))
				{
					const T sum = ((x * x + y * y) + ... + (z * z));
					return rt::sqrt_unchecked(sum);
				}
			}

			if constexpr (sizeof...(Last) == 0)
			{
				return gen::hypot_gen(x, y);
			}
			else
			{
				return hypot3(x, y, z...);
			}
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
