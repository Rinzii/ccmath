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
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "../../../__internal/support/multiply_add.hpp"
#include "pow_grid.hpp"
#include "pow_impl.hpp"
#include "powf_impl.hpp"
#include "powl.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		// Keep binary64 product residuals near ties. See https://arxiv.org/abs/0705.4369 and tools/proofs/math/power/small_powers.py.
		namespace small_power
		{
			using DoubleBits = support::fp::FPBits<double>;
			using Pair		 = types::DoubleDouble;

			template <bool Wide>
			CCM_ALWAYS_INLINE Pair first_square(double x) noexcept
			{
				const double p = x * x;
				if constexpr (Wide)
				{
					return {p, support::product_residual(x, x, -p)};
				}
				else
				{
					return {p, 0};
				}
			}

			template <bool Wide>
			CCM_ALWAYS_INLINE Pair square(Pair x) noexcept
			{
				const double p = x.hi * x.hi;
				if constexpr (Wide)
				{
					return {p, support::product_residual(x.hi, x.hi, -p) + (x.hi + x.hi) * x.lo};
				}
				else
				{
					return {p, 0.0};
				}
			}

			template <bool Wide>
			CCM_ALWAYS_INLINE Pair multiply(Pair x, double y) noexcept
			{
				const double p = x.hi * y;
				if constexpr (Wide)
				{
					return {p, support::product_residual(x.hi, y, -p) + y * x.lo};
				}
				else
				{
					return {p, 0.0};
				}
			}

			template <bool Wide>
			CCM_ALWAYS_INLINE Pair reciprocal(Pair x) noexcept
			{
				const double inv = 1.0 / x.hi;
				if constexpr (Wide)
				{
					return {inv, inv * (support::product_residual(-x.hi, inv, 1.0) - x.lo * inv)};
				}
				else
				{
					return {inv, 0.0};
				}
			}

			template <bool Wide>
			CCM_ALWAYS_INLINE Pair half_power(double x, bool inverse) noexcept
			{
				const double s = rt::sqrt_unchecked(x);
				if constexpr (Wide)
				{
					const double err = support::product_residual(-s, s, x);
					if (inverse)
					{
						const double q = 1.0 / support::fp::rounding_barrier(s);
						return {q, q * (support::product_residual(-q, s, 1.0) - (0.5 * q * q) * err)};
					}

					const double p = s * x;
					return {p, support::product_residual(s, x, -p) + (0.5 * s) * err};
				}
				else
				{
					return {inverse ? 1.0 / support::fp::rounding_barrier(s) : x * s, 0.0};
				}
			}

			template <class T, bool extended = false>
			CCM_ALWAYS_INLINE T round(Pair p) noexcept
			{
				if constexpr (cpp::is_same_v<T, float>)
				{
					// A binary32 value or midpoint has at least 28 trailing zero bits in binary64.
					constexpr cpp::uint32_t mask = (1U << 28) - 1;
					const auto bits				 = static_cast<cpp::uint32_t>(DoubleBits(p.hi).uintval());
					constexpr unsigned radius	 = extended ? 512 : 64;
					if (CCM_UNLIKELY(((bits + radius) & mask) <= 2 * radius))
					{
						return 0;
					}

					return static_cast<float>(p.hi);
				}
				else
				{
					// The interval test can raise inexact on exact powers. A zero correction is conclusive only in nearest mode.
					if (CCM_UNLIKELY(p.lo == 0))
					{
						return support::fenv::rounding_mode_is_round_to_nearest() ? static_cast<T>(p.hi) : T{};
					}

					const double rad = DoubleBits::abs_value(p.hi) * (extended ? 0x1p-61 : 0x1p-65);
					const double a = p.hi + (p.lo - rad), b = p.hi + (p.lo + rad);
					return a == b ? static_cast<T>(a) : T{};
				}
			}

			template <class T>
			CCM_NEVER_INLINE T binary_power(T base, T exp) noexcept
			{
				using Bits			= support::fp::FPBits<T>;
				constexpr bool wide = !cpp::is_same_v<T, float>;
				const Bits eb(exp);
				const auto y = eb.uintval() & ~Bits::sign_mask;
				if (y < Bits(T(1.5)).uintval() || y > Bits(T(64)).uintval())
				{
					return 0;
				}

				const int shift = static_cast<int>(Bits::fraction_length) - eb.get_exponent() - 1;
				if ((y & ((static_cast<typename Bits::storage_type>(1) << shift) - 1)) != 0)
				{
					return 0;
				}

				const auto m = Bits(base).uintval() & ~Bits::sign_mask;

				// These bounds keep binary64 residuals normal and limit |log2(result)| to 80 for binary32.
				constexpr T a = wide ? T(0x1p-8) : T(0.5);
				constexpr T b = wide ? T(0x1p8) : T(2);
				if (m - Bits(a).uintval() > Bits(b).uintval() - Bits(a).uintval())
				{
					if constexpr (wide)
					{
						return 0;
					}
					else if (y > Bits(10.0F).uintval())
					{
						return 0;
					}
				}

				const unsigned n = static_cast<unsigned>(eb.abs().get_val() * 2);
				const bool root	 = (n & 1U) != 0;
				if (root && base < 0)
				{
					return 0;
				}

				const double x = static_cast<double>(base);
				unsigned mask  = 64;

				while (mask > (n >> 1))
				{
					mask >>= 1;
				}

				Pair p{x, 0.0};

				while ((mask >>= 1) != 0)
				{
					p = square<wide>(p);
					if ((mask & (n >> 1)) != 0)
					{
						p = multiply<wide>(p, x);
					}
				}

				if (root)
				{
					const double s	  = rt::sqrt_unchecked(x);
					const double high = p.hi;
					p				  = multiply<wide>(p, s);
					if constexpr (wide)
					{
						p.lo += high * (0.5 * support::product_residual(-s, s, x) / s);
					}
				}

				if (eb.is_neg())
				{
					p = reciprocal<wide>(p);
				}

				return round<T, true>(p);
			}

			// All results here are normal so we can return zero to request the full calculation.
			template <class T>
			CCM_ALWAYS_INLINE T bounded(T base, T exp) noexcept
			{
				using Bits			= support::fp::FPBits<T>;
				constexpr bool wide = !cpp::is_same_v<T, float>;

				const auto y = Bits(exp).uintval();

				const auto xbits	= Bits(base).uintval();
				const auto m		= xbits & ~Bits::sign_mask;
				constexpr auto low	= Bits(T(wide ? 0x1p-64 : 0x1p-8)).uintval();
				constexpr auto high = Bits(T(wide ? 0x1p64 : 0x1p8)).uintval();
				if (m - low > high - low)
				{
					return 0;
				}

				if (y == Bits(T(1)).uintval())
				{
					return base;
				}

				// Otherwise the compiler can move the division ahead of the zero check.
				base		   = support::fp::rounding_barrier(base);
				const double x = static_cast<double>(base);
				if (y == Bits(T(2)).uintval())
				{
					return base * base;
				}

				if (y == Bits(T(-1)).uintval())
				{
					return T(1) / base;
				}

				if (y == Bits(T(0.5)).uintval() && xbits == m)
				{
					return rt::sqrt_unchecked(base);
				}

				if (y == Bits(T(3)).uintval())
				{
					return round<T>(multiply<wide>(first_square<wide>(x), x));
				}

				if (y == Bits(T(4)).uintval())
				{
					return round<T>(square<wide>(first_square<wide>(x)));
				}

				if (y == Bits(T(10)).uintval())
				{
					return round<T>(square<wide>(multiply<wide>(square<wide>(first_square<wide>(x)), x)));
				}

				if (y == Bits(T(-2)).uintval())
				{
					return round<T>(reciprocal<wide>(first_square<wide>(x)));
				}

				if (y == Bits(T(-3)).uintval())
				{
					return round<T>(reciprocal<wide>(multiply<wide>(first_square<wide>(x), x)));
				}

				if ((y == Bits(T(1.5)).uintval() || y == Bits(T(-0.5)).uintval()) && xbits == m)
				{
					return round<T>(half_power<wide>(x, y == Bits(T(-0.5)).uintval()));
				}

				return binary_power(base, exp);
			}
		} // namespace small_power

		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		CCM_ALWAYS_INLINE constexpr T pow_gen(T base, T exp) noexcept
		{

#ifndef CCM_CONFIG_DETERMINISTIC
			if constexpr (cpp::numeric_limits<T>::digits <= 53 && !support::fp::has_excess_precision<double>)
			{
				if (!support::is_constant_evaluated())
				{
					using Bits = support::fp::FPBits<T>;
					T quick{};

					// Half-integers through 64 use at most six fraction bits.
					if ((Bits(exp).uintval() & (Bits::fraction_mask >> 6)) == 0)
					{
						quick = small_power::bounded(base, exp);
					}
					else if constexpr (cpp::is_same_v<T, float>)
					{
						quick = impl::internal::impl::bounded_powf(base, exp);
					}
					else
					{
						quick = static_cast<T>(impl::internal::impl::bounded_pow(static_cast<double>(base), static_cast<double>(exp)));
					}

					if (quick != 0)
					{
						return quick;
					}
				}
			}
#endif
			if constexpr (cpp::is_same_v<T, float>)
			{
				return impl::powf_impl(base, exp);
			}
			else if constexpr (cpp::is_same_v<T, double>)
			{
				return impl::pow_impl(base, exp);
			}
			else if constexpr (cpp::is_same_v<T, long double>)
			{
				return powl_gen(base, exp);
			}
			else
			{
				return static_cast<T>(impl::pow_impl(static_cast<double>(base), static_cast<double>(exp)));
			}
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
