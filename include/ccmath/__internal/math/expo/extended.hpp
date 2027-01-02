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
#include "../../cpp/limits.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../types/normalized_float.hpp"
#include "../../types/sign.hpp"
#include "../extended_precision.hpp"
#include "../fmanip/ldexp_impl.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl::extended
	{
		// The 40-bit high word keeps exponent products exact even on x87. See tools/proofs/math/extended.sollya.
		inline constexpr long double LN2_HI = 0x1.62e42fefa2p-1L;
		inline constexpr long double LN2_LO = 0x1.9ef35793c7673007e5ed5e81e686p-41L;
		inline constexpr long double LOG2_E = 0x1.71547652b82fe1777d0ffda0d23ap0L;

		template <typename T>
		struct Coefficients
		{
			static constexpr int exp_degree = cpp::numeric_limits<T>::digits <= 64 ? 18 : 28;
			static constexpr int log_terms	= cpp::numeric_limits<T>::digits <= 64 ? 14 : 24;
			T factorial[exp_degree + 1]{};
			T odd[log_terms]{};

			constexpr Coefficients()
			{
				T product = 1;

				for (int n = 2; n <= exp_degree; ++n)
				{
					product *= n;
					factorial[n] = T{1} / product;
				}

				for (int n = 0; n < log_terms; ++n)
				{
					odd[n] = T{2} / T(2 * n + 3);
				}
			}
		};

		template <typename T>
		inline constexpr Coefficients<T> coefficients{};

		enum class Exponential
		{
			natural,
			binary,
			minus_one
		};

		template <Exponential Function, typename T>
		[[nodiscard]] constexpr T exponential(T x) noexcept
		{
			using Bits	 = support::fp::FPBits<T>;
			using Limits = cpp::numeric_limits<T>;
			using types::Sign;
			constexpr bool minus_one = Function == Exponential::minus_one;
			constexpr bool binary	 = Function == Exponential::binary;
			const Bits bits(x);
			if (bits.is_nan())
			{
				return support::fp::nan_from_inputs(x);
			}

			if (bits.is_inf())
			{
				return bits.is_neg() ? (minus_one ? T{-1} : T{0}) : x;
			}

			if (bits.is_zero())
			{
				return minus_one ? x : T{1};
			}

			if (bits.get_exponent() < -Limits::digits - 1)
			{
				return minus_one ? support::fp::round_with_small_correction(x, Sign::POS) : support::fp::round_with_small_correction(T{1}, bits.sign());
			}

			if (x >= T(Limits::max_exponent))
			{
				return support::fp::overflow_result<T>();
			}

			if (minus_one && x < T(-Limits::digits))
			{
				return support::fp::round_with_small_correction(T{-1}, Sign::POS);
			}

			if (x <= T(Limits::min_exponent - Limits::digits - 1))
			{
				return support::fp::underflow_result<T>();
			}

			if constexpr (binary)
			{
				const auto power = static_cast<int>(x);
				if (x == static_cast<T>(power))
				{
					return ldexp_impl(T{1}, power);
				}
			}

			const T scaled = binary ? x : x * T(LOG2_E);
			const int k	   = static_cast<int>(scaled + (x < 0 ? T(-0.5) : T(0.5)));
			const T r	   = binary ? (x - T(k)) * T(LN2_HI + LN2_LO) : (x - T(k) * T(LN2_HI)) - T(k) * T(LN2_LO);

			// Keep exp(r) - 1 separate to avoid cancellation near zero and at k = 1.
			constexpr auto & table = coefficients<T>;
			T p					   = table.factorial[table.exp_degree];

			for (int j = table.exp_degree - 1; j >= 2; --j)
			{
				p = table.factorial[j] + r * p;
			}

			if (k < Limits::min_exponent)
			{
				const Pair correction = add({r, 0.0L}, multiply(product(r, r), {p, 0.0L}));
				const Pair mantissa	  = add({1.0L, 0.0L}, correction);
				return ldexp_range(Bits{static_cast<T>(mantissa.hi)}, k, static_cast<T>(mantissa.lo));
			}

			const T delta = r + r * r * p;
			if constexpr (minus_one)
			{
				if (k == 0)
				{
					return delta;
				}

				if (k >= -Limits::digits && k <= Limits::digits)
				{
					return ldexp_impl((T{1} - ldexp_impl(T{1}, -k)) + delta, k);
				}
			}

			const T result = ldexp_impl(T{1} + delta, k);
			return minus_one ? result - T{1} : result;
		}

		// With t = d/(2+d), rounding t only affects terms of degree three and higher.
		template <typename T>
		[[nodiscard]] constexpr T log1p_tail(T d) noexcept
		{
			constexpr auto & table = coefficients<T>;
			const T t			   = d / (T{2} + d);
			const T z			   = t * t;
			T p					   = table.odd[table.log_terms - 1];

			for (int j = table.log_terms - 2; j >= 0; --j)
			{
				p = table.odd[j] + z * p;
			}

			const T h = T(0.5) * d * d;
			return t * (h + z * p) - h;
		}

		template <typename T>
		[[nodiscard]] constexpr T reduce_log(T x, int & exponent) noexcept
		{
			types::NormalizedFloat<T> norm(x);
			exponent	  = norm.exponent;
			norm.exponent = 0;
			T m			  = static_cast<T>(norm);

			if (m > static_cast<T>(0x1.6a09e667f3bcc908b2fb1366ea95p0L))
			{
				m *= T{0.5};
				++exponent;
			}

			return m - T{1};
		}

		enum class Logarithm
		{
			natural,
			binary,
			decimal,
			one_plus
		};

		template <Logarithm Function, typename T>
		[[nodiscard]] constexpr T logarithm(T x) noexcept
		{
			using Bits	 = support::fp::FPBits<T>;
			using Limits = cpp::numeric_limits<T>;
			const Bits bits(x);
			if (!bits.is_finite())
			{
				return support::fp::log_exceptional_result<Function == Logarithm::binary>(x);
			}

			T correction{};
			if constexpr (Function == Logarithm::one_plus)
			{
				if (bits.is_zero())
				{
					return x;
				}

				if (x <= T{-1})
				{
					return support::fp::log_exceptional_result(x == T{-1} ? T{0} : x);
				}

				if (bits.get_exponent() < -Limits::digits - 1)
				{
					return support::fp::round_with_small_correction(x, types::Sign::NEG);
				}

				if (x >= T(-0.29) && x <= T(0.41))
				{
					return x + log1p_tail(x);
				}

				// Adding 1 at the largest exponent can overflow when rounding upward.
				if (bits.get_exponent() <= Limits::digits)
				{
					const T sum = T{1} + x;
					correction	= (x > 1 ? (x - sum) + T{1} : (T{1} - sum) + x) / sum;
					x			= sum;
				}
			}
			else if (bits.is_zero() || bits.is_neg())
			{
				return support::fp::log_exceptional_result<Function == Logarithm::binary>(x);
			}

			if (x == T{1})
			{
				return T{0};
			}

			int k{};
			const auto d = reduce_log(x, k);
			const T tail = log1p_tail(d) + correction;
			if constexpr (Function == Logarithm::binary)
			{
				return T(k) + (d + tail) * T(LOG2_E);
			}
			else if constexpr (Function == Logarithm::decimal)
			{
				constexpr T log10_e = T(0x1.bcb7b1526e50e32a6ab7555f5a68p-2L);
				constexpr T high	= T(0x1.34413509f6p-2L);
				constexpr T low		= T(0x1.9fef311f12b35816f922f04d5a62p-42L);
				return T(k) * high + ((d + tail) * log10_e + T(k) * low);
			}
			else
			{
				return T(k) * T(LN2_HI) + (d + (tail + T(k) * T(LN2_LO)));
			}
		}
	} // namespace impl::extended

CCM_END_INTERNAL_NAMESPACE

/// \endcond
