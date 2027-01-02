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

#include "../../../math/expo/__log/kernel.hpp"
#include "../../../math/expo/__log1p/kernel.hpp"
#include "../../../math/numbers.hpp"
#include "../../../math/trig/__sin/kernel.hpp"
#include "../../config/abi.hpp"
#include "../../cpp/limits.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../types/dyadic_float.hpp"
#include "../../types/number_pair.hpp"
#include "../../types/sign.hpp"
#include "../expo/extended.hpp"
#include "../fmanip/ldexp_impl.hpp"
#include "../nearest/integral_round.hpp"
#include "gamma_tables.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		// Taking the log of an already rounded gamma loses precision near 1 and 2.
		template <typename T>
		struct ExtendedGamma
		{
			using Bits	 = support::fp::FPBits<T>;
			using Pair	 = types::NumberPair<T>;
			using Limits = cpp::numeric_limits<T>;

			static constexpr Pair add(T a, T b) noexcept
			{
				const T hi = a + b;
				const T t  = hi - a;
				return {hi, (a - (hi - t)) + (b - t)};
			}

			static constexpr Pair multiply(Pair a, Pair b) noexcept
			{
				using U				= typename Bits::storage_type;
				constexpr auto mask = ~((U{1} << ((Limits::digits + 1) / 2)) - U{1});
				const T ah			= Bits(Bits(a.hi).uintval() & mask).get_val();
				const T bh			= Bits(Bits(b.hi).uintval() & mask).get_val();
				const T al			= a.hi - ah;
				const T bl			= b.hi - bh;
				const T hi			= a.hi * b.hi;
				const T lo			= (((ah * bh - hi) + ah * bl) + al * bh) + al * bl;
				return add(hi, lo + (a.lo * b.hi + a.hi * b.lo));
			}

			static constexpr Pair divide(Pair a, Pair b) noexcept
			{
				const T q		= a.hi / b.hi;
				const auto term = multiply({q, T{0}}, b);
				return {q, ((a.hi - term.hi) + (a.lo - term.lo)) / b.hi};
			}

			// Near a root the rounded quotient can be one with the entire logarithm in the low word.
			static constexpr T log_abs(Pair value) noexcept
			{
				if (value.hi < 0)
				{
					value = {-value.hi, -value.lo};
				}

				const T correction = value.lo / value.hi;
				if (value.hi >= T(0.75) && value.hi <= T(1.375))
				{
					const T delta = value.hi - T{1};
					return delta + (extended::log1p_tail(delta) + correction);
				}

				return gen::log_gen(value.hi) + correction;
			}

			static constexpr Pair central(T t, bool compensate) noexcept
			{
				if (t == 0)
				{
					return {T{1}, T{0}};
				}

				constexpr auto & c	 = data::WIDE_GAMMA;
				constexpr unsigned n = sizeof(c) / sizeof(c[0]);

				// Near negative roots, cancellation can cost nearly the entire significand.
				const unsigned low_terms = compensate ? n : 3;

				T head{};
				for (unsigned i = n; i > low_terms; --i)
				{
					head = c[i - 1][0] + head * t;
				}

				Pair p{head, T{0}};
				for (unsigned i = low_terms; i > 0; --i)
				{
					const Pair term = multiply(p, {t, T{0}});
					p				= add(c[i - 1][0], term.hi);
					p.lo += c[i - 1][1] + term.lo;
				}

				const Pair delta = multiply(p, {t, T{0}});
				auto value		 = add(T{1}, delta.hi);
				value.lo += delta.lo;
				return value;
			}

			// Form the difference before division to retain the low bits of Gamma - 1.
			static constexpr T log_near_root(int n, T t) noexcept
			{
				using Real		   = types::DyadicFloat<Limits::digits == 64 ? 192 : 256>;
				constexpr auto & c = data::WIDE_GAMMA;
				const Real z{t}, one{T{1}};
				Real p{};

				for (unsigned j = sizeof(c) / sizeof(c[0]); j > 0; --j)
				{
					const auto coeff = quick_add(Real{c[j - 1][0]}, Real{c[j - 1][1]});
					p				 = quick_add(quick_mul(p, z), coeff);
				}

				const auto numerator = quick_add(one, quick_mul(p, z));
				Real denominator	 = one;

				for (int j = n; j < 2; ++j)
				{
					denominator = quick_mul(denominator, quick_add(Real{T(j)}, z));
				}

				denominator.sign = types::Sign::POS;
				const auto delta = quick_mul(quick_sub(numerator, denominator), approx_reciprocal(denominator));
				return gen::log1p_gen(delta.template generic_as<T, false>());
			}

			static constexpr T stirling(T x, T reflection = T{0}) noexcept
			{
				// tools/proofs/math/check_references.py checks this overflow threshold and its predecessor.
				constexpr T overflow = Limits::digits == 64 ? T(0x5.c6aa645fffef5fa8p+16368L)
															: T(0x5.c6aa645fffef5fa912b9b480f7d8p+16368L); // First lgamma overflow, x87 or binary128.
				if (x >= overflow)
				{
					return support::fp::overflow_result<T>();
				}

				if (Bits(x).get_exponent() >= Limits::digits)
				{
					const T main = gen::log_gen(x) - T{1};

					// Halve x first since rounding main up can overflow the product at the last finite input.
					const T half = (x / 2) * main;
					return half > Limits::max() / 2 ? Limits::max() : 2 * half;
				}

				// For x >= 64 the first omitted Bernoulli term bounds the remainder.
				constexpr T coeff[]{T{1} / 12,
									-T{1} / 360,
									T{1} / 1260,
									-T{1} / 1680,
									T{1} / 1188,
									-T{691} / 360360,
									T{1} / 156,
									-T{3617} / 122400,
									T{43867} / 244188,
									-T{174611} / 125400,
									T{77683} / 5796,
									-T{236364091} / 1506960,
									T{657931} / 300,
									-T{3392780147LL} / 93960};
				const T inv	   = T{1} / x;
				const T square = inv * inv;
				T tail{};

				for (unsigned j = Limits::digits == 64 ? 7U : 14U; j > 0; --j)
				{
					tail = coeff[j - 1] + square * tail;
				}

				int k{};
				const auto d		= extended::reduce_log(x, k);
				const auto exponent = static_cast<T>(k);
				const T high		= exponent * extended::LN2_HI - T{1};
				const T low			= extended::log1p_tail(d) + exponent * extended::LN2_LO;
				const Pair product	= multiply(add(x, T{-0.5}), add(high, d + low));

				constexpr T half_log_two_pi = T(0x1.d67f1c864beb4a69297920028832p-1L);
				return product.hi + (product.lo + ((half_log_two_pi - T{0.5}) + inv * tail + reflection));
			}

			template <bool Logarithm>
			static constexpr T evaluate(T x) noexcept
			{
				using types::Sign;
				const Bits bits(x);
				const T a = bits.abs().get_val();
				if (bits.is_nan())
				{
					return support::fp::nan_from_inputs(x);
				}

				if (bits.is_inf() && (Logarithm || !bits.is_neg()))
				{
					return Bits::inf().get_val();
				}

				if (bits.is_zero() || (bits.is_neg() && x == support::fp::directional_round<support::fp::rounding_mode::eTowardZero>(x)))
				{
					if (Logarithm || bits.is_zero())
					{
						support::fenv::report_error(ERANGE, CCM_FE_DIVBYZERO);
						return Bits::inf(Logarithm ? Sign::POS : bits.sign()).get_val();
					}

					support::fenv::report_error(EDOM, CCM_FE_INVALID);
					return Bits::quiet_nan().get_val();
				}

				if (x == 1 || x == 2)
				{
					return Logarithm ? T{0} : T{1};
				}

				if (bits.get_exponent() < -Limits::digits - 1)
				{
					if constexpr (Logarithm)
					{
						return -gen::log_gen(a);
					}

					if (a <= Limits::min() / 4)
					{
						return support::fp::overflow_result<T>(bits.sign());
					}

					return T{1} / x - numbers::egamma_v<T>; // Euler-Mascheroni constant.
				}

				if constexpr (Logarithm)
				{
					if (a >= 64)
					{
						if (x > 0)
						{
							return stirling(x);
						}

						const T frac	 = a - support::fp::directional_round<support::fp::rounding_mode::eTowardZero>(a);
						const T distance = frac > T(0.5) ? T{1} - frac : frac;
						const T sine	 = gen::sin_gen(numbers::pi_v<T> * distance);
						return -stirling(a, gen::log_gen(a) + gen::log_gen(sine) - gen::log_gen(numbers::pi_v<T>));
					}
				}
				else
				{
					constexpr T overflow =
						Limits::digits == 64 ? T(0x6.db8c603359a9711p+8L) : T(0x6.db8c603359a971081bc4a2e9dfd4p+8L); // First tgamma overflow, x87 or binary128.
					if (x >= overflow)
					{
						return support::fp::overflow_result<T>();
					}

					// Below -1800 even the representable values closest to the poles underflow.
					if (x <= -1800)
					{
						const T integer = support::fp::directional_round<support::fp::rounding_mode::eTowardZero>(a);
						const bool odd	= integer / 2 != support::fp::directional_round<support::fp::rounding_mode::eTowardZero>(integer / 2);
						return support::fp::underflow_result<T>(odd ? Sign::POS : Sign::NEG);
					}
				}

				const int n = static_cast<int>(x + (x < 0 ? T{-0.5} : T{0.5}));
				const T t	= x - static_cast<T>(n);
				Pair value	= central(t, Logarithm && x < 0);

				constexpr int scale_step = 4096; // Leave room for the next 128 factors.

				const bool reciprocal = n < 2;

				int scale = 0;
				Pair product{T{1}, T{0}};
				for (int j = reciprocal ? n : 2; j < (reciprocal ? 2 : n); ++j)
				{
					product = multiply(product, add(static_cast<T>(j), t));
					if ((j & 127) == 0 && Bits(product.hi).get_exponent() > scale_step) // Check every 128 factors.
					{
						product = {ldexp_impl(product.hi, -scale_step), ldexp_impl(product.lo, -scale_step)};
						scale += scale_step;
					}
				}

				const Pair result = reciprocal ? divide(value, product) : multiply(value, product);
				if constexpr (Logarithm)
				{
					if (Bits::abs_value(Bits::abs_value(result.hi) - T{1}) < 4096 * Limits::epsilon()) // Cancellation near a log-gamma root.
					{
						return log_near_root(n, t);
					}

					return log_abs(result);
				}
				else
				{
					return ldexp_impl(result.hi + result.lo, reciprocal ? -scale : scale);
				}
			}
		};
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE
#endif
/// \endcond
