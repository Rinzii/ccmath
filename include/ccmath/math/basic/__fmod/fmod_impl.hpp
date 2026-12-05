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

#include "ccmath/__internal/predef/unlikely.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/support/helpers/internal_ldexp.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__copysign/kernel.hpp"
#include "ccmath/math/fmanip/__copysign/policy.hpp"
#include "ccmath/math/fmanip/__scalbn/kernel.hpp"
#include "ccmath/math/fmanip/__scalbn/policy.hpp"

#include <cstdint>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	namespace impl
	{
		// Reduce modulo eight times the divisor to retain the quotient bits required by remquo.
		template <typename T>
		constexpr T wide_remainder(T x, T y, int * quotient)
		{
			using Bits	  = support::fp::FPBits<T>;
			using Storage = typename Bits::storage_type;
			const Bits x_bits(x);
			const Bits y_bits(y);
			const T ax = x_bits.abs().get_val();
			const T ay = y_bits.abs().get_val();
			int q	   = 0;
			T rem	   = ax;
			if (!x_bits.is_zero() && !y_bits.is_inf() && ax >= ay)
			{
				const types::NormalizedFloat<T> nx(ax), ny(ay);
				const Storage modulus = ny.mantissa << 3;
				Storage r			  = nx.mantissa;
				for (int gap = nx.exponent - ny.exponent; gap > 0;)
				{
					constexpr int chunk = Bits::storage_length - Bits::fraction_length - 4;
					static_assert(chunk > 0);
					const int step = gap < chunk ? gap : chunk;
					r			   = (r << step) % modulus;
					gap -= step;
				}

				q = static_cast<int>(r / ny.mantissa);
				r %= ny.mantissa;
				rem = support::helpers::constexpr_ldexp(static_cast<T>(r), ny.exponent - static_cast<int>(Bits::fraction_length));
			}

			if (quotient != nullptr)
			{
				const T distance = ay - rem;
				if (rem > distance || (rem == distance && (q & 1) != 0))
				{
					rem = -distance;
					q	= (q + 1) & 7;
				}

				*quotient = x_bits.sign() == y_bits.sign() ? q : -q;
			}

			return x_bits.is_neg() ? -rem : rem;
		}

		// Exact floating-point remainder for any IEEE type, read straight off FPBits. Each magnitude is
		// an integer significand scaled by a power of two, abs(v) == get_explicit_mantissa(v) *
		// 2^(get_explicit_exponent(v) - mant_bits), an identity FPBits gives for normals and subnormals
		// alike. The remainder of abs(x) by abs(y) is then
		// ((sig_x * 2^gap) mod sig_y) * 2^(exp_y - mant_bits), with gap the difference of the two binade
		// exponents. The modular product is built a chunk of bits at a time with 64-bit arithmetic, so
		// the loop runs in gap / chunk steps instead of one step per bit, and the result stays exact for
		// every magnitude and independent of the active rounding mode.
		template <typename T>
		constexpr T fmod_impl(T x, T y) noexcept
		{
			static_assert(std::is_floating_point_v<T>, "fmod_impl requires a floating-point type");
			// The reduction lifts the significand into a uint64_t and shifts it by chunk = 63 - mant_bits
			// bits, so it only supports types up to binary64. Wider types (80-bit or 128-bit long double)
			// would give a non-positive chunk and must reduce through the double kernel at the call site.
			static_assert(std::numeric_limits<T>::digits <= 53, "fmod_impl only supports types up to binary64");
			using FPBits_t = support::fp::FPBits<T>;

			const FPBits_t x_bits(x);
			const FPBits_t y_bits(y);

			// NaN for an infinite dividend, a zero divisor, or a NaN argument.
			if (CCM_UNLIKELY(x_bits.is_inf() || y_bits.is_zero() || x_bits.is_nan() || y_bits.is_nan()))
			{
				return FPBits_t::quiet_nan().get_val();
			}

			// Compare magnitudes through the exponent and significand bits. For finite values that integer
			// order matches the floating-point order, so this also covers fmod(x, +/-inf) = x.
			const auto x_mag = x_bits.abs().uintval();
			const auto y_mag = y_bits.abs().uintval();

			// Any abs(x) < abs(y) returns x unchanged.
			if (x_mag < y_mag)
			{
				return x;
			}

			// abs(x) == abs(y) leaves a zero that keeps the sign of x.
			if (x_mag == y_mag)
			{
				return support::is_constant_evaluated() ? gen::copysign_gen(static_cast<T>(0), x) : rt::copysign_rt(static_cast<T>(0), x);
			}

			constexpr int mant_bits = std::numeric_limits<T>::digits - 1;
			// Largest shift that keeps a reduced significand (below 2^(mant_bits + 1)) inside 64 bits.
			constexpr int chunk = 63 - mant_bits;

			const int exp_x			  = x_bits.get_explicit_exponent();
			const int exp_y			  = y_bits.get_explicit_exponent();
			const std::uint64_t sig_y = static_cast<std::uint64_t>(y_bits.get_explicit_mantissa());
			std::uint64_t r			  = static_cast<std::uint64_t>(x_bits.get_explicit_mantissa()) % sig_y;

			for (int gap = exp_x - exp_y; gap > 0;)
			{
				const int step = gap < chunk ? gap : chunk;
				r			   = (r << step) % sig_y;
				gap -= step;
			}

			if (r == 0)
			{
				return support::is_constant_evaluated() ? gen::copysign_gen(static_cast<T>(0), x) : rt::copysign_rt(static_cast<T>(0), x);
			}

			if (support::is_constant_evaluated())
			{
				return gen::copysign_gen(gen::scalbn_gen(static_cast<T>(r), exp_y - mant_bits), x);
			}

			return rt::copysign_rt(rt::scalbn_rt(static_cast<T>(r), exp_y - mant_bits), x);
		}
	} // namespace impl

	// Thin wrapper so the public dispatch reads the same as the other basic functions. float and
	// double evaluate natively. long double is reduced through the double kernel by the caller,
	// matching the existing fmodl and remquol convention.
	template <typename T>
	constexpr T fmod(T x, T y) noexcept
	{
		return impl::fmod_impl(x, y);
	}

} // namespace ccm::_internal

/// \endcond
