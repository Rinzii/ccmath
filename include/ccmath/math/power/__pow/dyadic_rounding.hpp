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
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/types/big_int.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen::impl::internal::impl::pow_int_detail
	{
		// At x = 2^a * (1+t), the tangent is 2^(a*y) * (1+y*t). Test it only on the exact half-ulp grid.
		[[nodiscard]] constexpr bool round_near_power_of_two(cpp::uint64_t mant, int a, double y, cpp::uint64_t n, int k, double & result) noexcept
		{
			using Bits					 = support::fp::FPBits<double>;
			constexpr cpp::uint64_t unit = cpp::uint64_t{1} << Bits::fraction_length;
			const bool below			 = mant > unit + unit / 2;
			const auto d				 = below ? 2 * unit - mant : mant - unit;
			if (d == 0 || d > (unit >> (24 - static_cast<int>(below))) || y < -8.0 || y > 8.0 || y == 1.0)
			{
				return false;
			}

			a += static_cast<int>(below);

			// A nonzero d has at most 29 trailing zeros here. No half-grid offset exists for k > 31.
			if (k < 0 || k > 31 || (k > 10 && a != 0) || (k <= 10 && a % (1 << k) != 0))
			{
				return false;
			}

			const Bits y_bits(y);
			const int b = a == 0 ? 0 : a / (1 << k) * static_cast<int>(n) * (y_bits.is_neg() ? -1 : 1);
			if (b <= -1022 || b >= 1023)
			{
				return false;
			}

			// For |t| <= 2^-24 and |y| <= 8, bound the Taylor remainder by |y(y-1)|*t^2 and require the bound to be below 2^-54.
			const auto p	 = static_cast<cpp::int64_t>(n) * (y_bits.is_neg() ? -1 : 1);
			const auto diff	 = p - (cpp::int64_t{1} << k);
			const auto adiff = static_cast<cpp::uint64_t>(diff < 0 ? -diff : diff);
			const int t_exp	 = -static_cast<int>(Bits::fraction_length) - static_cast<int>(below);
			if (support::bit_width(n) + support::bit_width(adiff) - 2 * k + 2 * (support::bit_width(d) + t_exp) > -54)
			{
				return false;
			}

			// An offset of one half-ulp equals 2^-54 below one and 2^-53 above one.
			const bool neg_offset = below != y_bits.is_neg();
			const int shift		  = t_exp - k + (neg_offset ? 54 : 53);
			if (shift < 0 && support::countr_zero(d) < -shift)
			{
				return false;
			}

			const auto offset		 = shift < 0 ? (d >> -shift) * n : (d << shift) * n;
			const auto center		 = static_cast<cpp::uint64_t>(b + Bits::exponent_bias) << Bits::fraction_length;
			auto lower				 = neg_offset ? center - (offset + 1) / 2 : center + offset / 2;
			const bool above_tangent = y < 0.0 || y > 1.0;
			const bool midpoint		 = (offset & 1U) != 0;
			if (!midpoint && !above_tangent)
			{
				--lower;
			}

			switch (support::fenv::get_rounding_mode())
			{
			case CCM_FE_UPWARD	 : ++lower; break;
			case CCM_FE_TONEAREST: lower += midpoint ? above_tangent : !above_tangent; break;
			default				 : break;
			}

			result = Bits(lower).get_val();
			return true;
		}

		// A normalized lower or upper endpoint, independent of the hardware rounding mode.
		template <unsigned Words>
		struct PowerEndpoint
		{
			using Word = types::BigInt<64 * Words, false, cpp::uint64_t>;
			Word mant;
			int exp;

			[[nodiscard]] static constexpr PowerEndpoint from(cpp::uint64_t m, int e) noexcept
			{
				const int shift = support::countl_zero(m);
				Word norm{};
				norm[Words - 1] = m << shift;
				return {norm, e - shift - static_cast<int>(64 * (Words - 1))};
			}

			[[nodiscard]] constexpr PowerEndpoint mul(const PowerEndpoint & b, bool up) const noexcept
			{
				const auto full	 = mant.ful_mul(b.mant);
				const bool carry = (full[2 * Words - 1] >> 63) != 0;
				Word high{};
				for (unsigned i = 0; i < Words; ++i)
				{
					high[i] = carry ? full[i + Words] : (full[i + Words] << 1) | (full[i + Words - 1] >> 63);
				}

				int e = exp + b.exp + static_cast<int>(64 * Words) - static_cast<int>(!carry);
				if (up)
				{
					auto lost = carry ? full[Words - 1] : full[Words - 1] << 1;
					for (unsigned i = 0; i + 1 < Words; ++i)
					{
						lost |= full[i];
					}

					if (lost != 0 && (++high).is_zero())
					{
						high[Words - 1] = cpp::uint64_t{1} << 63;
						++e;
					}
				}

				return {high, e};
			}

			[[nodiscard]] constexpr PowerEndpoint pow(unsigned n, bool up) const noexcept
			{
				auto v = *this;
				for (int bit = support::bit_width(n) - 2; bit >= 0; --bit)
				{
					v = v.mul(v, up);
					if (((n >> bit) & 1U) != 0)
					{
						v = v.mul(*this, up);
					}
				}

				return v;
			}

			[[nodiscard]] constexpr bool operator<(const PowerEndpoint & b) const noexcept
			{
				return exp != b.exp ? exp < b.exp : mant < b.mant;
			}
		};

		// Positive powers are monotone. Compare the upper bound of one side with the lower bound of the other.
		template <unsigned Words>
		struct PowerComparison
		{
			PowerEndpoint<Words> x_low, x_high;
			bool reciprocal;

			[[nodiscard]] static constexpr PowerComparison from(cpp::uint64_t x, int ex, int n) noexcept
			{
				const auto xm  = PowerEndpoint<Words>::from(x, ex);
				const auto num = static_cast<unsigned>(n < 0 ? -n : n);
				return {xm.pow(num, false), xm.pow(num, true), n < 0};
			}

			[[nodiscard]] constexpr bool separated(cpp::uint64_t r, int er, unsigned degree, bool below) const noexcept
			{
				auto v = PowerEndpoint<Words>::from(r, er).pow(degree, below);
				if (!reciprocal)
				{
					return below ? v < x_low : x_high < v;
				}

				v			   = v.mul(below ? x_high : x_low, below);
				const auto one = PowerEndpoint<Words>::from(1, 0);
				return below ? v < one : one < v;
			}
		};

		[[nodiscard]] constexpr int compare_power_intervals(cpp::uint64_t x, int ex, int n, cpp::uint64_t r, int er, unsigned degree) noexcept
		{
			const auto cmp = PowerComparison<2>::from(x, ex, n);
			if (cmp.separated(r, er, degree, true))
			{
				return -1;
			}

			return cmp.separated(r, er, degree, false) ? 1 : 0;
		}

		struct PowerBoundary
		{
			cpp::uint64_t sig;
			int exp;

			[[nodiscard]] static constexpr PowerBoundary from(cpp::uint64_t u, bool midpoint) noexcept
			{
				using Bits = support::fp::FPBits<double>;
				const Bits bits(u);
				const auto sig = bits.get_explicit_mantissa();
				const int e	   = (bits.get_biased_exponent() == 0 ? -1022 : bits.get_exponent()) - static_cast<int>(Bits::fraction_length);
				return midpoint ? PowerBoundary{2 * sig + 1, e - 1} : PowerBoundary{sig, e};
			}
		};

		// For y = n/d compare r^d with x^n, or r^d * x^|n| with 1 for a negative exponent.
		template <unsigned MaxNumerator, unsigned MaxDegree>
		[[nodiscard]] constexpr double round_small_dyadic(cpp::uint64_t x_mant, int x_exp, int numerator, int degree, double approximation,
														  int mode = support::fenv::get_rounding_mode()) noexcept
		{
			using Bits = support::fp::FPBits<double>;

			// The reciprocal comparison needs both products. The midpoint has one bit more than a binary64 significand.
			constexpr unsigned width = 53 * MaxNumerator + 54 * MaxDegree;
			using Wide				 = types::BigInt<(width + 63) / 64 * 64, false, cpp::uint64_t>;
			const bool reciprocal	 = numerator < 0;
			const int magnitude		 = reciprocal ? -numerator : numerator;
			const auto seed			 = Bits(approximation).abs().uintval();

			// Strict inequalities certify the entire rounding cell. An overlap or a tie still needs the wider comparison.
			if constexpr (MaxDegree > 1)
			{
				if (seed > Bits::min_normal().uintval() && seed < Bits::max_normal().uintval())
				{
					const bool midpoint = mode == CCM_FE_TONEAREST;
					const auto lower	= seed - static_cast<unsigned>(midpoint || mode == CCM_FE_UPWARD);
					const auto a		= PowerBoundary::from(lower, midpoint);
					const auto b		= PowerBoundary::from(lower + 1, midpoint);
					const auto cmp		= PowerComparison<1>::from(x_mant, x_exp - static_cast<int>(Bits::fraction_length), numerator);
					const auto d		= static_cast<unsigned>(degree);
					if (cmp.separated(a.sig, a.exp, d, true))
					{
						if (cmp.separated(b.sig, b.exp, d, false))
						{
							return Bits(seed).get_val();
						}

						// A rounded root followed by division can put the estimate one cell away.
						if (lower + 2 <= Bits::max_normal().uintval() && cmp.separated(b.sig, b.exp, d, true))
						{
							const auto next = PowerBoundary::from(lower + 2, midpoint);
							if (cmp.separated(next.sig, next.exp, d, false))
							{
								return Bits(seed + 1).get_val();
							}
						}
					}
					else if (cmp.separated(a.sig, a.exp, d, false))
					{
						const auto prev = PowerBoundary::from(lower - 1, midpoint);
						if (cmp.separated(prev.sig, prev.exp, d, true))
						{
							return Bits(seed - 1).get_val();
						}
					}
				}
			}

			auto compare = [&](cpp::uint64_t u, bool midpoint) constexpr
			{
				const auto [sig, e] = PowerBoundary::from(u, midpoint);
				if (sig == 0)
				{
					return -1;
				}

				if constexpr (MaxNumerator > 15)
				{
					const int cmp =
						compare_power_intervals(x_mant, x_exp - static_cast<int>(Bits::fraction_length), numerator, sig, e, static_cast<unsigned>(degree));
					if (cmp != 0)
					{
						return cmp;
					}
				}

				Wide x_power(x_mant);
				for (int i = 1; i < magnitude; ++i)
				{
					x_power.mul(x_mant);
				}

				const int power_exp	 = magnitude * (x_exp - static_cast<int>(Bits::fraction_length));
				const Wide rhs		 = reciprocal ? Wide(1) : x_power;
				const int rhs_shift	 = support::countl_zero(rhs);
				const Wide target	 = rhs << static_cast<unsigned>(rhs_shift);
				const int target_exp = (reciprocal ? 0 : power_exp) - rhs_shift;
				Wide power			 = reciprocal ? x_power : Wide(1);
				for (int i = 0; i < degree; ++i)
				{
					power.mul(sig);
				}

				const int shift = support::countl_zero(power);
				const int de	= degree * e + (reciprocal ? power_exp : 0) - shift - target_exp;
				if (de != 0)
				{
					return de;
				}

				const Wide value = power << static_cast<unsigned>(shift);
				return static_cast<int>(value > target) - static_cast<int>(value < target);
			};

			// Infinity is the upper sentinel. The midpoint above max finite uses the same spacing as the binade below it.
			constexpr auto inf = Bits::inf().uintval();
			auto lo			   = seed < inf ? seed : inf - 1;
			int cmp			   = compare(lo, false);
			if (cmp > 0 && lo != 0)
			{
				cmp = compare(--lo, false);
			}

			if (cmp != 0 && (cmp > 0 || (lo + 1 < inf && compare(lo + 1, false) <= 0)))
			{
				auto hi = cmp > 0 ? lo : inf;
				lo		= cmp > 0 ? 0 : lo + 1;
				while (hi - lo > 1)
				{
					const auto mid = lo + (hi - lo) / 2;
					if (compare(mid, false) <= 0)
					{
						lo = mid;
					}
					else
					{
						hi = mid;
					}
				}

				cmp = compare(lo, false);
			}

			if (cmp != 0)
			{
				switch (mode)
				{
				case CCM_FE_UPWARD: ++lo; break;
				case CCM_FE_TONEAREST:
					cmp = compare(lo, true);
					lo += cmp < 0 || (cmp == 0 && (lo & 1U) != 0);
					break;
				default: break;
				}
			}

			return Bits(lo).get_val();
		}
	} // namespace gen::impl::internal::impl::pow_int_detail

CCM_END_INTERNAL_NAMESPACE

/// \endcond
