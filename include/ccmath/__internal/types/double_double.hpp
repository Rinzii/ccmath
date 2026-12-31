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

#include "../config/abi.hpp"
#include "../cpp/cstdint.hpp"
#include "../math/accel/scalar.hpp"
#include "../predef/has_builtin.hpp" // IWYU pragma: keep
#include "../support/bit_cast.hpp"
#include "../support/fenv/host_fenv.hpp"
#include "../support/fenv/rounding_mode.hpp"
#include "../support/fp/directional_rounding_utils.hpp"
#include "../support/fp/fma.hpp"
#include "../support/fp/narrow_eval.hpp"
#include "../support/is_constant_evaluated.hpp"
#include "../support/math_support.hpp"
#include "number_pair.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		using DoubleDouble = NumberPair<double>;

		// Dekker's split needs the rounded product even when the compiler can contract across statements.
		[[nodiscard]] constexpr double dekker_product(double a, double b)
		{
#if !defined(CCMATH_USE_FUSED_MULTIPLY_ADD) && (defined(__FMA__) || defined(__FMA4__) || defined(__AVX2__) || defined(__ARM_FEATURE_FMA) || defined(_M_ARM64))
			if (!support::is_constant_evaluated())
			{
				return support::fp::rounding_barrier(a * b);
			}
#endif
			return a * b;
		}

		// Veltkamp split. See Boldo on the exponent limits: https://doi.org/10.1007/11814771_6
		constexpr DoubleDouble split(double a)
		{
			// Splitting constant = 2^ceil(prec(double)/2) + 1 = 2^27 + 1.
			constexpr double C = 0x1.0p27 + 1.0;
			const double t1	   = dekker_product(C, a);
			const double t2	   = a - t1;
			const double hi	   = t1 + t2;

			// Construct each pair once to avoid extra member writes during constant evaluation.
			return {hi, a - hi};
		}

		// Dekker recovers the product error in round to nearest if the splits stay finite and the error is representable: https://doi.org/10.1007/BF01397083
		[[nodiscard]] constexpr DoubleDouble dekker_mult(double a, double b)
		{
			const DoubleDouble as = split(a);
			const DoubleDouble bs = split(b);
			const double hi		  = dekker_product(a, b);
			const double t1		  = (as.hi * bs.hi) - hi;
			const double t2		  = (as.hi * bs.lo) + t1;
			const double t3		  = (as.lo * bs.hi) + t2;

			return {hi, (as.lo * bs.lo) + t3};
		}

		// The smallest split has spacing 2^(-990 - 52). At the upper limit even the split intermediates fit (990 + 32 <= 1023).
		inline constexpr int EXACT_FMA_CT_MIN_OPERAND_EXPONENT = -990;

		// Even with two full significands the product is a multiple of 2^-1004. A nonzero residual stays normal.
		inline constexpr int EXACT_FMA_CT_MIN_TERM_EXPONENT = -900;
		inline constexpr int EXACT_FMA_CT_MAX_EXPONENT		= 990;

		// Knuth's 2Sum gives the exact residual in either operand order for a finite sum in round to nearest (TAOCP vol. 2 section 4.2.2).
		[[nodiscard]] constexpr DoubleDouble two_sum(double a, double b)
		{
			// Error analysis for 2Sum: https://doi.org/10.1145/3054947
			DoubleDouble sum{};
			support::two_sum(sum.hi, sum.lo, a, b);
			return sum;
		}

		// Listing 1 of Boldo and Melquiond uses 2Sum because either operand can be larger: https://doi.org/10.1109/TC.2007.70819
		[[nodiscard]] constexpr double add_round_to_odd(double a, double b)
		{
			const DoubleDouble s = two_sum(a, b);
			if (s.lo == 0.0)
			{
				return s.hi;
			}

			const auto bits = support::bit_cast<cpp::uint64_t>(s.hi);
			if ((bits & 1U) != 0U)
			{
				return s.hi;
			}

			// The residual points to the odd neighbor. Incrementing the bit pattern moves away from zero.
			const bool away_from_zero = (s.lo > 0.0) != (s.hi < 0.0);
			return support::bit_cast<double>(away_from_zero ? bits + 1U : bits - 1U);
		}

		// Algorithm 1 of Boldo and Melquiond rounds the residuals to odd to recover the nearest final sum within the bounds above.
		[[nodiscard]] constexpr double fma_round_to_odd(double x, double y, double z)
		{
			const DoubleDouble u = dekker_mult(x, y);

			// With only one nonzero error term, the final addition already rounds once.
			if (u.lo == 0.0)
			{
				return u.hi + z;
			}

			const DoubleDouble t = two_sum(z, u.hi);
			if (t.lo == 0.0)
			{
				return t.hi + u.lo;
			}

			const double v = add_round_to_odd(t.lo, u.lo);
			return t.hi + v;
		}

		// Reading the exponent bits directly saves constexpr work and avoids evaluating a product that might overflow.
		[[nodiscard]] constexpr int exact_fma_ct_exponent(double v)
		{
			return static_cast<int>((support::bit_cast<cpp::uint64_t>(v) >> 52U) & 0x7FFU) - 1023;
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

		enum class ExactFmaCtRoute : cpp::uint8_t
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

		// The quiet software FMA preserves the product residual without raising spurious inexact or range exceptions.
		constexpr double exact_fma(double x, double y, double z) noexcept // NOLINT(bugprone-exception-escape)
		{
			if (support::is_constant_evaluated())
			{
				// The constexpr arithmetic here rounds to nearest even when the configured mode is directed.
				if constexpr (support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST)
				{
					const ExactFmaCtRoute route = exact_fma_ct_route(x, y, z);
					double result				= 0.0;
					if (exact_fma_ct_apply(route, x, y, z, result))
					{
						return result;
					}
				}

				return support::fp::generic_fma(x, y, z);
			}

#if defined(CCMATH_USE_FUSED_MULTIPLY_ADD) && !defined(CCM_CONFIG_DETERMINISTIC)
			if (rt::use_native_math())
			{
				return support::fp::round_in_current_mode<rt::ScalarMath<double>::fmadd>(x, y, z);
			}
#else
	#ifdef CCMATH_RUNTIME_FMA
			// Hardware FMA can set inexact so only use it here if the flag is already set and masked.
			constexpr unsigned inexact = _MM_MASK_INEXACT | _MM_EXCEPT_INEXACT;
			if ((_mm_getcsr() & inexact) == inexact && support::fp::fma_internal::can_use_hardware_fma(x, y, z))
			{
				return support::fp::round_in_current_mode<rt::ScalarMath<double>::fmadd>(x, y, z);
			}
	#endif
	#if defined(CCMATH_HAS_SCALAR_SSE2) && !defined(__FMA__) && !defined(__FMA4__) && !defined(__AVX2__)
			// The intermediate products can also raise inexact.
			if constexpr (!support::fp::has_excess_precision<double>)
			{
				constexpr unsigned check = _MM_EXCEPT_INEXACT | _MM_MASK_INEXACT;
				if ((_mm_getcsr() & (check | _MM_ROUND_MASK)) == check)
				{
					const int ex = exact_fma_ct_exponent(x);
					const int ey = exact_fma_ct_exponent(y);
					const int ez = exact_fma_ct_exponent(z);

					if (exact_fma_ct_product_in_range(ex, ey) && exact_fma_ct_addend_in_range(ez))
					{
						return fma_round_to_odd(x, y, z);
					}
				}
			}
	#endif
#endif

			return support::fp::generic_fma(x, y, z);
		}

		// For finite |a| >= |b| without overflow, FastTwoSum is exact in round to nearest. Directed rounding can lose low bits of the residual (Jeannerod and
		// Zimmermann, https://doi.org/10.1109/ARITH64983.2025.00030).
		constexpr DoubleDouble exact_add(double a, double b)
		{
			DoubleDouble sum{};
			support::fast_two_sum(sum.hi, sum.lo, a, b);
			return sum;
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
#ifdef CCMATH_USE_FUSED_MULTIPLY_ADD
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
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond
