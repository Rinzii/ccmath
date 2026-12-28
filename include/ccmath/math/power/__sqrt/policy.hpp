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

#include "../../../__internal/config/arch/check_scalar_support.hpp"
#include "../../../__internal/math/accel/scalar.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "kernel.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::rt
{

	template <typename T>
	inline constexpr bool has_native_sqrt = ScalarMath<T>::available;

#ifdef CCMATH_HAS_SCALAR_X87
	template <>
	inline constexpr bool has_native_sqrt<long double> = true;

	CCM_NEVER_INLINE inline long double sqrt_extended_fallback(long double x) noexcept
	{
		return gen::sqrt_gen(x);
	}

	CCM_ALWAYS_INLINE long double x87_root(long double num) noexcept
	{
		long double root;
		__asm__ volatile("fsqrt" : "=t"(root) : "0"(num));
		return root;
	}
#endif

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	T sqrt_unchecked(T num)
	{
		if constexpr (ScalarMath<T>::available)
		{
			if (!use_native_math())
			{
				return gen::sqrt_gen(num);
			}

			return ScalarMath<T>::sqrt(scalar_input(num));
		}
#ifdef CCMATH_HAS_SCALAR_X87
		else if constexpr (std::is_same_v<T, long double>)
		{
			// FSQRT needs full x87 precision and masked denormal exceptions here. Fall back without changing the control word.
			unsigned short control;
			__asm__ volatile("fnstcw %0" : "=m"(control));
			if (CCM_UNLIKELY((control & 0x302U) != 0x302U))
				return sqrt_extended_fallback(num);
			return x87_root(num);
		}
#endif
		else
		{
			return gen::sqrt_gen<T>(num);
		}
	}

	template <typename T>
	constexpr T sqrt_domain_nan() noexcept
	{
		return support::fp::FPBits<T>::quiet_nan(types::Sign::NEG).get_val();
	}

	template <typename T>
#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_32)
	// Inlining avoids an x87 return on Win32.
	CCM_ALWAYS_INLINE
#else
	// Clang can speculate a packed NEON square root and raise invalid when reporting is disabled.
	CCM_NEVER_INLINE
#endif
		T sqrt_exceptional(T num)
	{
		using Bits = support::fp::FPBits<T>;
		const Bits bits(num);
		if (bits == Bits::inf())
			return num;
		if (bits.is_zero())
			return num;
		if (bits.is_nan())
			return support::fp::nan_from_inputs(num);
		return support::fp::domain_error(sqrt_domain_nan<T>(), types::Sign::POS);
	}

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	CCM_ALWAYS_INLINE T sqrt_rt(T num)
	{
		using Bits = support::fp::FPBits<T>;
#ifdef CCMATH_HAS_SCALAR_X87
		if constexpr (std::is_same_v<T, long double>)
		{
	#if defined(__x86_64__) && defined(__GCC_ASM_FLAG_OUTPUTS__) && (!defined(__EDG_VERSION__) || __EDG_VERSION__ >= 700) && defined(CCM_CONFIG_HAS_FENV) &&   \
		!defined(CCM_MATH_HAS_NO_EXCEPT)
			// The +t constraint keeps num on the x87 stack for FUCOMI, which leaves quiet NaNs alone.
			unsigned short control;
			__asm__ volatile("fnstcw %0" : "=m"(control), "+t"(num));
			if ((control & 0x303U) == 0x303U)
			{
				bool nonnegative;
				__asm__ volatile("fucomi {%2, %1|%1, %2}" : "=@ccae"(nonnegative) : "t"(num), "u"(0.0L));
				if (nonnegative)
					return x87_root(num);
			}
	#endif
			const Bits bits(num);
			// A normal x87 encoding must have its explicit integer bit set.
			const unsigned word = static_cast<unsigned>(bits.uintval() >> 64);
			if (CCM_UNLIKELY(word >= 0x7fffU))
				return sqrt_exceptional(num);
			if (CCM_UNLIKELY(word != 0 && !bits.get_implicit_bit()))
				return sqrt_exceptional(num);
			return sqrt_unchecked(num);
		}
#endif
		const Bits bits(num);
#if defined(CCMATH_HAS_SCALAR_SSE2) || defined(CCMATH_HAS_SCALAR_NEON64)
		if constexpr (ScalarMath<T>::available)
		{
	#if defined(_MSC_VER) && defined(CCM_TARGET_ARCH_X86_64) && defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCM_CONFIG_HAS_FENV) &&                             \
		!defined(CCM_MATH_HAS_NO_EXCEPT)
			// Classify small inputs by encoding so DAZ cannot hide a negative subnormal.
			if (ScalarMath<T>::below_min_normal(scalar_input(num)))
			{
				// Clang can fold a combined zero test into a floating-point comparison that also matches subnormals under DAZ.
				if (bits.uintval() < Bits::min_normal().uintval())
				{
					if (bits.uintval() == 0)
						return num;
					return ScalarMath<T>::sqrt_subnormal(scalar_input(num));
				}
				if (bits.uintval() == Bits::sign_mask)
					return num;
				return support::fp::domain_error(sqrt_domain_nan<T>(), types::Sign::POS);
			}
			return sqrt_unchecked(num);
	#else
			// Both endpoints have zero low words so we only need the high word on Win32.
			constexpr unsigned shift = sizeof(T) == 4 ? 23 : 20;
			constexpr unsigned low	 = 1U << shift;
			constexpr unsigned high	 = (sizeof(T) == 4 ? 255U : 2047U) << shift;
			const auto w			 = static_cast<unsigned>(bits.uintval() >> (sizeof(T) == 4 ? 0 : 32));
		#if defined(CCMATH_COMPILER_MSVC) && defined(CCM_TARGET_ARCH_X86_32)
			if (CCM_UNLIKELY(w - low >= high - low))
			{
				if (w >= low)
					return sqrt_exceptional(num);
				if (bits.uintval() == 0)
					return num;
				return ScalarMath<T>::sqrt_subnormal(scalar_input(num));
			}
			return sqrt_unchecked(num);
		#else
			// Returning the original encoding here can make GCC copy every normal root through an integer register.
			if (w - low < high - low)
			{
				return sqrt_unchecked(num);
			}

			if (w < low && bits.uintval() != 0)
			{
				return use_native_math() ? ScalarMath<T>::sqrt_subnormal(scalar_input(num)) : gen::sqrt_gen(num);
			}

			return sqrt_exceptional(num);
		#endif
	#endif
		}
		else
#endif
		{
			// Check the encoding before sqrt can raise invalid on negative inputs or signaling NaNs.
			if (CCM_UNLIKELY(bits.uintval() > Bits::inf().uintval()))
			{
				return sqrt_exceptional(num);
			}
			return sqrt_unchecked(num);
		}
	}

} // namespace ccm::_internal::rt

/// \endcond
