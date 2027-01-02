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
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/attributes/never_inline.hpp"
#include "../../predef/likely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fp/directional_rounding_utils.hpp"
#include "../../support/fp/fma.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../types/normalized_float.hpp"
#include "../../types/sign.hpp"
#include "../fmanip/ldexp_impl.hpp"
#include "erf_data.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl::gaussian
	{
		template <class T>
		using Bits = support::fp::FPBits<T>;

		template <class T>
		[[nodiscard]] constexpr T head(T x) noexcept
		{
			using U					= typename Bits<T>::storage_type;
			constexpr int tail_size = (cpp::numeric_limits<T>::digits + 1) / 2;
			return Bits<T>(Bits<T>(x).uintval() & ~((U(1) << tail_size) - 1)).get_val();
		}

		// Scaling an inexact intermediate can be exact, leaving the underflow flag clear.
		template <class T>
		[[nodiscard]] constexpr T scaled(T x, int k) noexcept
		{
			const T result = ldexp_impl(x, k);
			if (Bits<T>(result).is_subnormal())
			{
				support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
			}

			return result;
		}

		[[nodiscard]] CCM_ALWAYS_INLINE constexpr double cubic(double z, double z2, const double * p) noexcept
		{
			return (p[0] + z * p[1]) + z2 * (p[2] + z * p[3]);
		}

		template <int N>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr double polynomial(double z, const double * p) noexcept
		{
			static_assert(N == 8 || N == 12 || N == 16);
			const double z2 = z * z;
			const double z4 = z2 * z2;
			const double a	= cubic(z, z2, p) + z4 * cubic(z, z2, p + 4);
			if constexpr (N == 8)
			{
				return a;
			}
			else
			{
				const double z8 = z4 * z4;
				const double b	= cubic(z, z2, p + 8);
				if constexpr (N == 12)
				{
					return a + z8 * b;
				}
				else
				{
					return a + z8 * (b + z4 * cubic(z, z2, p + 12));
				}
			}
		}

		template <class T>
		struct WidePolynomials
		{
			static constexpr unsigned central_degree = cpp::numeric_limits<T>::digits == 64 ? 15 : 24;
			static constexpr unsigned terms			 = cpp::numeric_limits<T>::digits == 64 ? 14 : 22;
			static constexpr unsigned exp_degree	 = cpp::numeric_limits<T>::digits == 64 ? 10 : 15;
			T exponential[exp_degree + 1]{};
			T residual[central_degree + 1]{};
			T coeff[56][terms]{};

			constexpr WidePolynomials() noexcept
			{
				exponential[0] = 1;

				for (unsigned j = 1; j <= exp_degree; ++j)
				{
					exponential[j] = exponential[j - 1] / T(j);
				}

				residual[0] = T(TWO_OVER_ROOT_PI_MINUS_ONE);
				T u			= T(TWO_OVER_ROOT_PI);

				for (unsigned j = 1; j <= central_degree; ++j)
				{
					u			= -u / T(j);
					residual[j] = u / T(2 * j + 1);
				}

				for (unsigned i = 0; i < 56; ++i)
				{
					const auto & row = WIDE[i];
					auto & p		 = coeff[i];
					p[0]			 = row.derivative;
					p[1]			 = row.center * row.derivative;

					for (unsigned j = 2; j < terms; ++j)
					{
						p[j] = T(2) * (row.center * T(j) * p[j - 1] - T(j - 1) * p[j - 2]) / T(j * (j + 1));
					}
				}
			}
		};

		template <class T>
		inline constexpr WidePolynomials<T> WIDE_POLY{};

		// Split 1 - x only where the subtraction can lose a bit.
		template <bool Complement, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T central(T x) noexcept
		{
			constexpr int digits = cpp::numeric_limits<T>::digits;
			if constexpr (digits <= 53)
			{
				const double v	  = static_cast<double>(x);
				const double z	  = v * v;
				const double p	  = digits == 24 ? polynomial<8>(z, CENTRAL_F) : polynomial<12>(z, CENTRAL_D);
				const double tail = v * p;
				if constexpr (!Complement)
				{
					return static_cast<T>(v + (support::is_constant_evaluated() ? tail : support::fp::rounding_barrier(tail)));
				}
				else if constexpr (digits == 24)
				{
					return static_cast<T>(1.0 - (v + tail));
				}
				else
				{
					if (Bits<double>(v).get_exponent() < -26)
					{
						return static_cast<T>(1.0 - (v + tail));
					}

					const double h = head(v);
					return static_cast<T>((1.0 - h) - ((v - h) + tail));
				}
			}
			else
			{
				const T z			 = x * x;
				const auto & p		 = WIDE_POLY<T>.residual;
				constexpr unsigned n = WidePolynomials<T>::central_degree;
				T v					 = p[n];

				for (unsigned j = n; j > 0; --j)
				{
					v = p[j - 1] + z * v;
				}

				const T tail = x * v;
				if constexpr (!Complement)
				{
					return x + (support::is_constant_evaluated() ? tail : support::fp::rounding_barrier(tail));
				}
				else
				{
					if (Bits<T>(x).get_exponent() < -(digits / 2 - 1))
					{
						return T(1) - (x + tail);
					}

					const T h = head(x);
					return (T(1) - h) - ((x - h) + tail);
				}
			}
		}

		// Evaluate erfc directly to avoid cancellation when erf rounds to one.
		template <bool Complement, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T reflect(T x, T tail) noexcept
		{
			if constexpr (Complement)
			{
				return x < 0 ? T(2) - tail : tail;
			}
			else
			{
				return x < 0 ? tail - T(1) : T(1) - tail;
			}
		}

		template <bool Complement, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T middle(T x, T a) noexcept
		{
			constexpr int digits = cpp::numeric_limits<T>::digits;
			if constexpr (digits <= 53)
			{
				// The intervals [1/2,1), [1,2), and [2,4) use 4, 16, and 64 cells respectively.
				const auto key	   = static_cast<cpp::uint32_t>(Bits<double>(static_cast<double>(a)).uintval() >> 32);
				const auto section = (key >> 20) - 1022U;
				const unsigned j   = ((key & 0xfffffU) >> (18 - 2 * section)) + OFFSETS[section];
				const auto & row   = CELLS[j];
				const double z	   = row.center - static_cast<double>(a);
				const double q	   = polynomial<digits == 24 ? 8 : 12>(z, row.coeff);
				const double tail  = row.hi + (row.lo + z * q);
				return static_cast<T>(reflect<Complement>(static_cast<double>(x), tail));
			}
			else
			{
				const auto index	 = static_cast<unsigned>(a * T(16)) - 8;
				const auto & row	 = WIDE[index];
				const T z			 = row.center - a;
				const auto & coeff	 = WIDE_POLY<T>.coeff[index];
				constexpr unsigned n = WidePolynomials<T>::terms;
				T p					 = coeff[n - 1];

				for (unsigned j = n - 1; j > 0; --j)
				{
					p = coeff[j - 1] + z * p;
				}

				return reflect<Complement>(x, row.hi + (row.lo + z * p));
			}
		}

		template <class T>
		[[nodiscard]] constexpr T square_tail(T a, T square) noexcept
		{
			const T h = head(a), l = a - h;
			return ((h * h - square) + T(2) * h * l) + l * l;
		}

		template <class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T exp_tail(T r) noexcept
		{
			if constexpr (cpp::numeric_limits<T>::digits == 53)
			{
				const double r2			 = r * r;
				const double r4			 = r2 * r2;
				const double lower_terms = r + r2 * (0.5 + r * (1.0 / 6));
				const double high		 = (1.0 / 24 + r * (1.0 / 120)) + r2 * (1.0 / 720 + r * (1.0 / 5040));
				return lower_terms + r4 * high;
			}
			else
			{
				constexpr unsigned n = WidePolynomials<T>::exp_degree;
				const auto & terms	 = WIDE_POLY<T>.exponential;
				T v					 = terms[n];

				for (unsigned j = n; j > 2; --j)
				{
					v = terms[j - 1] + r * v;
				}

				return r + r * r * v;
			}
		}

		template <class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T scaled_tail(T t) noexcept
		{
			constexpr int d = cpp::numeric_limits<T>::digits;
			if constexpr (d == 53)
			{
				return t * polynomial<16>(t, TAIL);
			}
			else
			{
				constexpr unsigned n = d == 64 ? 20 : 44;
				constexpr auto coeff = d == 64 ? TAIL_64 : TAIL_113;
				T p					 = coeff[n - 1];

				for (unsigned j = n - 1; j > 0; --j)
				{
					p = coeff[j - 1] + t * p;
				}

				return t * p;
			}
		}

		// For a >= 4, factor out exp(-a*a)/(a*sqrt(pi)) so only the final scaling can underflow.
		template <class T>
		[[nodiscard]] CCM_NEVER_INLINE constexpr T positive_tail(T a) noexcept
		{
			using E			= cpp::conditional_t<(cpp::numeric_limits<T>::digits <= 53), double, T>;
			constexpr int d = cpp::numeric_limits<E>::digits;
			const E x = static_cast<E>(a), square = x * x;

			// The product of k and the 37-bit high word is exact.
			const int k	 = static_cast<int>(square * 0x1.71547652b82fep5 + 0.5);
			const auto j = (0U - static_cast<unsigned>(k)) & 31U;
			const E high = SCALES[j].hi;
			const E low	 = d == 53 ? E(SCALES[j].lo) : E(SCALE_LO[j]);
			const E r	 = (E(k) * 0x1.62e42fefap-6 - square) + (E(k) * E(LN2_OVER_32_LO) - square_tail(x, square));
			const E e	 = exp_tail(r);
			const E p	 = scaled_tail(E(1) / square);
			const E corr = (e + p) + e * p;

			const E q = high / x;
			const E h = head(q), l = q - h;
			const E u = head(x), v = x - u;
			const E rem = (((high - h * u) - l * u) - h * v) - l * v;

			// The binary64 high word leaves a significant cross term at wider precisions.
			const E unit = d == 53 ? low : low * (1 + corr);
			const E val	 = q + ((unit + rem) + high * corr) / x;
			return scaled(static_cast<T>(val), -((k + 31) / 32));
		}

		template <bool Complement, class T>
		[[nodiscard]] CCM_NEVER_INLINE constexpr T tiny(Bits<T> bits) noexcept
		{
			if (bits.is_zero())
			{
				return Complement ? T(1) : bits.get_val();
			}

			if constexpr (Complement)
			{
				return support::fp::round_with_small_correction(T(1), bits.is_neg() ? types::Sign::POS : types::Sign::NEG);
			}
			else
			{
				// Normalize before multiplication to support DAZ and FTZ.
				auto normal		= types::NormalizedFloat<T>::from_finite_nonzero(bits);
				const int scale = normal.exponent;
				normal.exponent = 0;
				const T y		= static_cast<T>(normal);
#ifndef CCMATH_HAS_FENV_EXCEPTIONS
				// Even erf(denorm_min) can raise inexact before the explicit underflow check.
				constexpr T correction = static_cast<T>(TWO_OVER_ROOT_PI_MINUS_ONE);
				return scaled(support::fp::generic_fma(y, correction, y), scale);
#else
				if constexpr (support::fp::deterministic_math && cpp::is_same_v<T, double>)
				{
					constexpr double correction = static_cast<double>(TWO_OVER_ROOT_PI_MINUS_ONE);
					return scaled(y + y * correction, scale);
				}
				else
				{
					return scaled(y + y * static_cast<T>(TWO_OVER_ROOT_PI_MINUS_ONE), scale);
				}
#endif
			}
		}

		template <bool Complement, class T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T evaluate(T x) noexcept
		{
			using types::Sign;
			using B = Bits<T>;
			const B bits(x);
			constexpr int d = cpp::numeric_limits<T>::digits;
			if constexpr (d == 64)
			{
				if (bits.is_nan())
				{
					return support::fp::nan_from_inputs(x);
				}
			}

			const int exponent = bits.get_exponent();
			if (CCM_LIKELY(exponent >= -d - 2 && exponent < 2))
			{
				if (exponent < -1)
				{
					return central<Complement>(x);
				}

				return middle<Complement>(x, bits.abs().get_val());
			}

			if (exponent < -d - 2)
			{
				return tiny<Complement>(bits);
			}

			if (bits.is_nan())
			{
				return support::fp::nan_from_inputs(x);
			}

			const bool neg = bits.is_neg();
			if (bits.is_inf())
			{
				return Complement ? (neg ? T(2) : T(0)) : (neg ? T(-1) : T(1));
			}

			const T a				 = bits.abs().get_val();
			constexpr int saturation = d == 24 ? 4 : d == 53 ? 6 : d == 64 ? 7 : 10;
			if ((!Complement || neg) && a >= T(saturation))
			{
				if constexpr (Complement)
				{
					return support::fp::round_with_small_correction(T(2), Sign::NEG);
				}
				else
				{
					return support::fp::round_with_small_correction(neg ? T(-1) : T(1), neg ? Sign::POS : Sign::NEG);
				}
			}

			constexpr int underflow = d == 24 ? 11 : d == 53 ? 28 : 108;
			if (a >= T(underflow))
			{
				return support::fp::underflow_result<T>();
			}

			return reflect<Complement>(x, positive_tail(a));
		}
	} // namespace impl::gaussian

CCM_END_INTERNAL_NAMESPACE

/// \endcond
