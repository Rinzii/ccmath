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

#include "ccmath/__internal/predef/has_builtin.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/fp/fma.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/__internal/support/multiply_add.hpp"
#include "ccmath/__internal/types/number_pair.hpp"
#include "ccmath/math/basic/__fma/builtin.hpp"

#include <cstdint>

namespace ccm
{

	/// \cond CCMATH_INTERNAL
	namespace _internal::types
	{
		using DoubleDouble = NumberPair<double>;

		// Veltkamp split. See Boldo on the exponent limits: https://doi.org/10.1007/11814771_6
		constexpr DoubleDouble split(double a)
		{
			DoubleDouble r{0.0, 0.0};
			// Splitting constant = 2^ceil(prec(double)/2) + 1 = 2^27 + 1.
			constexpr double C = 0x1.0p27 + 1.0;
			const double t1	   = C * a;
			const double t2	   = a - t1;
			r.hi			   = t1 + t2;
			r.lo			   = a - r.hi;
			return r;
		}

		// Dekker recovers the product error in round to nearest if the splits stay finite and the error is representable: https://doi.org/10.1007/BF01397083
		[[nodiscard]] constexpr DoubleDouble dekker_mult(double a, double b)
		{
			DoubleDouble r{0.0, 0.0};
			const DoubleDouble as = split(a);
			const DoubleDouble bs = split(b);
			r.hi				  = a * b;
			const double t1		  = (as.hi * bs.hi) - r.hi;
			const double t2		  = (as.hi * bs.lo) + t1;
			const double t3		  = (as.lo * bs.hi) + t2;
			r.lo				  = (as.lo * bs.lo) + t3;
			return r;
		}

		// The smallest split has spacing 2^(-990 - 52). At the upper limit even the split intermediates fit (990 + 32 <= 1023).
		inline constexpr int EXACT_FMA_CT_MIN_OPERAND_EXPONENT = -990;
		// Even with two full significands the product is a multiple of 2^-1004. A nonzero residual stays normal.
		inline constexpr int EXACT_FMA_CT_MIN_TERM_EXPONENT = -900;
		inline constexpr int EXACT_FMA_CT_MAX_EXPONENT		= 990;

		// Knuth's 2Sum (TAOCP vol. 2, sec. 4.2.2) gives the exact residual in either order if the sum does not overflow in round to nearest.
		[[nodiscard]] constexpr DoubleDouble two_sum(double a, double b)
		{
			DoubleDouble r{0.0, 0.0};
			r.hi = a + b;
			// Error analysis for 2Sum: https://doi.org/10.1145/3054947
			const double a1 = r.hi - b;
			const double b1 = r.hi - a1;
			const double da = a - a1;
			const double db = b - b1;
			r.lo			= da + db;
			return r;
		}

		// Boldo and Melquiond, listing 1, with 2Sum because either operand can be larger: https://doi.org/10.1109/TC.2007.70819
		[[nodiscard]] constexpr double add_round_to_odd(double a, double b)
		{
			const DoubleDouble s = two_sum(a, b);
			if (s.lo == 0.0)
			{
				return s.hi;
			}

			const auto bits = support::bit_cast<std::uint64_t>(s.hi);
			if ((bits & 1U) != 0U)
			{
				return s.hi;
			}

			// The residual points to the odd neighbor. Incrementing the bit pattern moves away from zero.
			const bool away_from_zero = (s.lo > 0.0) != (s.hi < 0.0);
			return support::bit_cast<double>(away_from_zero ? bits + 1U : bits - 1U);
		}

		// Boldo and Melquiond, algorithm 1: within the bounds above, rounding the residuals to odd gives the correct final sum in round to nearest.
		[[nodiscard]] constexpr double fma_round_to_odd(double x, double y, double z)
		{
			const DoubleDouble u = dekker_mult(x, y);
			const DoubleDouble t = two_sum(z, u.hi);
			const double v		 = add_round_to_odd(t.lo, u.lo);
			return t.hi + v;
		}

		// Reading the exponent bits directly saves constexpr work and avoids evaluating a product that might overflow.
		[[nodiscard]] constexpr int exact_fma_ct_exponent(double v)
		{
			return static_cast<int>((support::bit_cast<std::uint64_t>(v) >> 52U) & 0x7FFU) - 1023;
		}

		[[nodiscard]] constexpr bool exact_fma_ct_product_in_range(int ex, int ey)
		{
			return ex >= EXACT_FMA_CT_MIN_OPERAND_EXPONENT && ex <= EXACT_FMA_CT_MAX_EXPONENT && ey >= EXACT_FMA_CT_MIN_OPERAND_EXPONENT &&
				   ey <= EXACT_FMA_CT_MAX_EXPONENT && ex + ey >= EXACT_FMA_CT_MIN_TERM_EXPONENT && ex + ey <= EXACT_FMA_CT_MAX_EXPONENT;
		}

		[[nodiscard]] constexpr bool exact_fma_ct_addend_in_range(int ez)
		{
			return ez >= EXACT_FMA_CT_MIN_TERM_EXPONENT && ez <= EXACT_FMA_CT_MAX_EXPONENT;
		}

		[[nodiscard]] constexpr bool exact_fma_ct_in_range(double x, double y, double z)
		{
			return exact_fma_ct_product_in_range(exact_fma_ct_exponent(x), exact_fma_ct_exponent(y)) && exact_fma_ct_addend_in_range(exact_fma_ct_exponent(z));
		}

		enum class ExactFmaCtRoute : std::uint8_t
		{
			software,
			zero_product,
			zero_addend,
			in_range,
		};

		[[nodiscard]] constexpr ExactFmaCtRoute exact_fma_ct_route(double x, double y, double z)
		{
			constexpr int non_finite = 1024;

			const int ex = exact_fma_ct_exponent(x);
			const int ey = exact_fma_ct_exponent(y);
			const int ez = exact_fma_ct_exponent(z);

			if (x == 0.0 || y == 0.0)
			{
				return (ex != non_finite && ey != non_finite && ez != non_finite) ? ExactFmaCtRoute::zero_product : ExactFmaCtRoute::software;
			}

			if (!exact_fma_ct_product_in_range(ex, ey))
			{
				return ExactFmaCtRoute::software;
			}

			if (z == 0.0)
			{
				return ExactFmaCtRoute::zero_addend;
			}

			return exact_fma_ct_addend_in_range(ez) ? ExactFmaCtRoute::in_range : ExactFmaCtRoute::software;
		}

		// Only use result on a true return.
		[[nodiscard]] constexpr bool exact_fma_ct_apply(ExactFmaCtRoute route, double x, double y, double z, double & result)
		{
			switch (route)
			{
			case ExactFmaCtRoute::zero_product:
				// Keep the multiplication so a negative zero keeps its sign before the addition.
				result = (x * y) + z;
				return true;
			case ExactFmaCtRoute::zero_addend: result = x * y; return true;
			case ExactFmaCtRoute::in_range:
				// Let the software FMA determine the sign of an exact zero.
				result = fma_round_to_odd(x, y, z);
				return result != 0.0;
			case ExactFmaCtRoute::software: break;
			}
			return false;
		}

		[[nodiscard]] constexpr bool exact_fma_ct_nearest(double x, double y, double z, double & result)
		{
			return exact_fma_ct_apply(exact_fma_ct_route(x, y, z), x, y, z, result);
		}

		// True fused multiply-add for the error-free transforms below. This path stays on the quiet software fallback when a builtin is unavailable so the
		// residual remains exact without raising spurious public FE_INEXACT / range exceptions.
		constexpr double exact_fma(double x, double y, double z) noexcept // NOLINT(bugprone-exception-escape)
		{
			if (support::is_constant_evaluated())
			{
				// The constexpr arithmetic here rounds to nearest even when the configured mode is directed.
				if constexpr (support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST)
				{
					const ExactFmaCtRoute route = exact_fma_ct_route(x, y, z);
					if constexpr (builtin::has_constexpr_fma<double>)
					{
						if (route == ExactFmaCtRoute::in_range)
						{
							return support::fp::dispatch_fma_constexpr_builtin<double>::tonearest(x, y, z);
						}
					}

					double result = 0.0;
					if (exact_fma_ct_apply(route, x, y, z, result))
					{
						return result;
					}
				}

				return support::fp::generic_fma(x, y, z);
			}
#if CCM_HAS_BUILTIN(__builtin_fma)
			return __builtin_fma(x, y, z);
#else
			return support::fp::generic_fma(x, y, z);
#endif
		}

		// The output of Dekker's FastTwoSum algorithm is correct, i.e.:
		//   r.hi + r.lo = a + b exactly
		//   and |r.lo| < eps(r.lo)
		// if assumption: |a| >= |b|, or a = 0.
		constexpr DoubleDouble exact_add(double a, double b)
		{
			DoubleDouble r{0.0, 0.0};
			r.hi		   = a + b;
			const double t = r.hi - a;
			r.lo		   = b - t;
			return r;
		}

		// Assumption: |a.hi| >= |b.hi|
		constexpr DoubleDouble add(const DoubleDouble & a, const DoubleDouble & b)
		{
			const DoubleDouble r = exact_add(a.hi, b.hi);
			const double lo		 = a.lo + b.lo;
			return exact_add(r.hi, r.lo + lo);
		}

		// Assumption: |a.hi| >= |b|
		constexpr DoubleDouble add(const DoubleDouble & a, double b)
		{
			const DoubleDouble r = exact_add(a.hi, b);
			return exact_add(r.hi, r.lo + a.lo);
		}

		constexpr DoubleDouble exact_mult(double a, double b)
		{
#ifdef CCMATH_TARGET_CPU_HAS_FMA
			// GCC contracts the Veltkamp split into FMAs on these targets and breaks Dekker.
			if (!support::is_constant_evaluated())
			{
				DoubleDouble r{0.0, 0.0};
				r.hi = a * b;
				r.lo = exact_fma(a, b, -r.hi);
				return r;
			}
#endif
			return dekker_mult(a, b);
		}

		constexpr DoubleDouble quick_mult(double a, const DoubleDouble & b)
		{
			DoubleDouble r = exact_mult(a, b.hi);
			r.lo		   = exact_fma(a, b.lo, r.lo);
			return r;
		}

		constexpr DoubleDouble quick_mult(const DoubleDouble & a, const DoubleDouble & b)
		{
			DoubleDouble r	= exact_mult(a.hi, b.hi);
			const double t1 = exact_fma(a.hi, b.lo, r.lo);
			const double t2 = exact_fma(a.lo, b.hi, t1);
			r.lo			= t2;
			return r;
		}

	} // namespace _internal::types

	/// \endcond

	// Specialization for DoubleDouble FMA.
	/// \cond CCMATH_INTERNAL
	namespace _internal::support
	{
		// Assuming |c| >= |a * b|.
		template <>
		constexpr types::DoubleDouble multiply_add<types::DoubleDouble>(const types::DoubleDouble & x, const types::DoubleDouble & y,
																		const types::DoubleDouble & z)
		{
			return add(z, quick_mult(x, y));
		}
	} // namespace _internal::support

	/// \endcond

} // namespace ccm
