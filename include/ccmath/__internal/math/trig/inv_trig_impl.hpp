/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Float/double inverse trig adapted from LLVM-libc (acosf.h, inv_trigf_utils.h).

#pragma once

#include "../../../math/basic/__fabs/kernel.hpp"
#include "../../../math/basic/__fabs/policy.hpp"
#include "../../../math/compare/__isinf/kernel.hpp"
#include "../../../math/compare/__isnan/kernel.hpp"
#include "../../../math/numbers.hpp"
#include "../../../math/power/__sqrt/kernel.hpp"
#include "../../../math/power/__sqrt/policy.hpp"
#include "../../predef/unlikely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../support/multiply_add.hpp"
#include "../../support/poly_eval.hpp"
#include "inv_trig_data.hpp"
#include "inv_trig_long_double_impl.hpp"

#include <cerrno>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	namespace inv_trig_detail
	{
		// Evaluates the asin(x)/x approximation polynomial from inv_trig_data (argument x^2) in
		// parallel Estrin form, for |x| <= 1/2.
		template <typename T>
		constexpr T asin_eval(T xsq) noexcept
		{
			using namespace inv_trig_data;

			const T x4 = xsq * xsq;
			const T c0 = support::multiply_add(xsq, static_cast<T>(k_asin_coeffs[1]), static_cast<T>(k_asin_coeffs[0]));
			const T c1 = support::multiply_add(xsq, static_cast<T>(k_asin_coeffs[3]), static_cast<T>(k_asin_coeffs[2]));
			const T c2 = support::multiply_add(xsq, static_cast<T>(k_asin_coeffs[5]), static_cast<T>(k_asin_coeffs[4]));
			const T c3 = support::multiply_add(xsq, static_cast<T>(k_asin_coeffs[7]), static_cast<T>(k_asin_coeffs[6]));
			const T c4 = support::multiply_add(xsq, static_cast<T>(k_asin_coeffs[9]), static_cast<T>(k_asin_coeffs[8]));
			const T c5 = support::multiply_add(xsq, static_cast<T>(k_asin_coeffs[11]), static_cast<T>(k_asin_coeffs[10]));
			const T x8 = x4 * x4;
			const T d0 = support::multiply_add(x4, c1, c0);
			const T d1 = support::multiply_add(x4, c3, c2);
			const T d2 = support::multiply_add(x4, c5, c4);
			return support::polyeval(x8, d0, d1, d2);
		}

		// Two regions. For |x| <= 1/2, acos(x) = pi/2 - asin(x) via the asin polynomial. For
		// |x| > 1/2, acos(|x|) = 2 asin(sqrt((1-|x|)/2)), reflected to pi - r when x < 0.
		template <typename T>
		constexpr T acos_kernel(T x) noexcept
		{
			using namespace inv_trig_data;
			using fp_bits_t = support::fp::FPBits<T>;

			const T ax = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);

			if (ax <= static_cast<T>(0.5))
			{
				if (ax < static_cast<T>(0x1.0p-10))
				{
					return static_cast<T>(k_pi_over_2) + support::multiply_add(static_cast<T>(-0x1.5555555555555p-3) * x, x * x, -x);
				}

				const T xsq = x * x;
				const T x3	= x * xsq;
				const T r	= asin_eval<T>(xsq);
				return support::multiply_add(-x3, r, static_cast<T>(k_pi_over_2) - x);
			}

			fp_bits_t pos_bits(ax);
			const T xd = pos_bits.get_val();
			const T u  = support::multiply_add(static_cast<T>(-0.5), xd, static_cast<T>(0.5));
			const T cv = static_cast<T>(2) * (support::is_constant_evaluated() ? gen::sqrt_gen(u) : rt::sqrt_rt(u));
			const T r3 = asin_eval<T>(u);
			const T r  = support::multiply_add(cv * u, r3, cv);
			return x < static_cast<T>(0) ? static_cast<T>(k_pi) - r : r;
		}

		template <typename T>
		constexpr T asin_small_impl(T x) noexcept
		{
			const T ax = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);

			// asin(x) = x + x^3/6 + O(x^5). The cubic coefficient is +1/6 (this fast path previously
			// used -1/6, which underran by ~x^3/3 over the tiny-|x| band).
			if (ax < static_cast<T>(0x1.0p-14))
			{
				return x + x * x * x * static_cast<T>(0x1.5555555555555p-3);
			}

			// Float evaluates in double then rounds once. The same-type path is in the else so it is
			// discarded rather than left unreachable for the float instantiation (MSVC C4702).
			if constexpr (sizeof(T) == sizeof(float))
			{
				const double dx	 = static_cast<double>(x);
				const double xsq = dx * dx;
				const double r	 = asin_eval<double>(xsq);
				return static_cast<T>(dx + dx * xsq * r);
			}
			else
			{
				const T xsq = x * x;
				const T r	= asin_eval<T>(xsq);
				return x + x * xsq * r;
			}
		}
	} // namespace inv_trig_detail

	template <typename T>
	constexpr T acos_impl(T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		fp_bits_t bits(x);

		if (CCM_UNLIKELY(bits.is_nan()))
		{
			return support::fp::deterministic_result(x, x);
		}

		if (CCM_UNLIKELY(bits.is_inf()))
		{
			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return fp_bits_t::quiet_nan().get_val();
		}

		const T ax = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);
		if (ax > static_cast<T>(1))
		{
			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return fp_bits_t::quiet_nan().get_val();
		}

		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return extended::inverse_unit(x, true);
		}

		if (ax == static_cast<T>(1))
		{
			return x < static_cast<T>(0) ? static_cast<T>(numbers::pi_v<T>) : static_cast<T>(0);
		}

		return inv_trig_detail::acos_kernel(x);
	}

	template <typename T>
	constexpr T asin_impl(T x) noexcept
	{
		if (x == static_cast<T>(0))
		{
			return x;
		}

		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			const support::fp::FPBits<T> bits{x};
			if (bits.is_nan())
			{
				return support::fp::nan_from_inputs(x);
			}

			if (bits.abs().get_val() > 1.0L)
			{
				return acos_impl(x);
			}

			return extended::inverse_unit(x, false);
		}

		if ((support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x)) <= static_cast<T>(0.5))
		{
			return inv_trig_detail::asin_small_impl(x);
		}

		const T complement = acos_impl(x);
		if ((support::fp::deterministic_math || support::is_constant_evaluated()) && gen::isnan_gen(complement))
		{
			return complement;
		}

		return static_cast<T>(numbers::pi_v<T>) / static_cast<T>(2) - complement;
	}

	template <typename T, typename EvaluationType = std::conditional_t<std::is_same_v<T, float>, double, T>>
	constexpr T atan_impl(T x) noexcept
	{
		const support::fp::FPBits<T> bits(x);
		if (bits.get_exponent() < -(std::numeric_limits<T>::digits + 1) / 2)
		{
			return support::fp::round_with_small_correction(x, bits.is_neg() ? types::Sign::POS : types::Sign::NEG);
		}

		// The |x|<=1 path composes sqrt, a division, and asin. In float those roundings compound to
		// ~5 ULP. Evaluate float atan through the double kernel and round once (double atan is within
		// a couple of double ULP, so the float result is effectively correctly rounded). The double
		// path lives in the else so it is discarded for float rather than left as unreachable code,
		// which MSVC rejects under /W4 (C4702).
		if constexpr (!std::is_same_v<T, EvaluationType>)
		{
			return static_cast<T>(atan_impl(static_cast<EvaluationType>(x)));
		}
		else
		{
			if (CCM_UNLIKELY(gen::isnan_gen(x)))
			{
				return x;
			}

			const bool neg = x < static_cast<T>(0);
			const T ax	   = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);

			if (CCM_UNLIKELY(gen::isinf_gen(ax)))
			{
				return neg ? -static_cast<T>(numbers::pi_v<T>) / static_cast<T>(2) : static_cast<T>(numbers::pi_v<T>) / static_cast<T>(2);
			}

			if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
			{
				return extended::atan_finite(x, 1.0L);
			}

			if (ax > static_cast<T>(1))
			{
				const T pi_over_2 = static_cast<T>(numbers::pi_v<T>) / static_cast<T>(2);
				const T recip	  = static_cast<T>(1) / ax;

				T small{};
				if (recip < static_cast<T>(0x1.0p-14))
				{
					const T recip_sq = recip * recip;
					small			 = recip + recip_sq * recip * static_cast<T>(-0x1.5555555555555p-2);
				}
				else
				{
					small = atan_impl(recip);
				}

				return neg ? -pi_over_2 + small : pi_over_2 - small;
			}

			if (ax < static_cast<T>(0x1.0p-14))
			{
				const T ax_sq = ax * ax;
				const T val	  = ax + ax_sq * ax * static_cast<T>(-0x1.5555555555555p-2);
				return neg ? -val : val;
			}

			const T root = support::is_constant_evaluated() ? gen::sqrt_gen(static_cast<T>(1) + ax * ax) : rt::sqrt_rt(static_cast<T>(1) + ax * ax);
			return asin_impl(neg ? -ax / root : ax / root);
		}
	}

	// Resolves the atan2 special values (NaN, infinite, or zero operands, including signed zero)
	// first, then reduces the general case to atan(y/x) with a quadrant correction by the sign
	// of x.
	template <typename T>
	constexpr T atan2_impl(T y, T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		if (CCM_UNLIKELY(gen::isnan_gen(y) || gen::isnan_gen(x)))
		{
			if constexpr (support::fp::deterministic_math)
			{
				return support::fp::nan_from_inputs(y, x);
			}
			else
			{
				return support::is_constant_evaluated() ? fp_bits_t::quiet_nan().get_val() : y + x;
			}
		}

		if (CCM_UNLIKELY(gen::isinf_gen(x)))
		{
			const T pi = static_cast<T>(numbers::pi_v<T>);

			if (x > static_cast<T>(0))
			{
				if (CCM_UNLIKELY(gen::isinf_gen(y)))
				{
					if (y > static_cast<T>(0))
					{
						return pi / static_cast<T>(4);
					}

					if (y < static_cast<T>(0))
					{
						return -pi / static_cast<T>(4);
					}

					return y;
				}

				if (y > static_cast<T>(0))
				{
					return static_cast<T>(0);
				}

				if (y < static_cast<T>(0))
				{
					return static_cast<T>(-0.0);
				}

				return y;
			}

			if (CCM_UNLIKELY(gen::isinf_gen(y)))
			{
				if (y > static_cast<T>(0))
				{
					return static_cast<T>(3) * pi / static_cast<T>(4);
				}

				if (y < static_cast<T>(0))
				{
					return -static_cast<T>(3) * pi / static_cast<T>(4);
				}

				return fp_bits_t(y).is_neg() ? -pi : pi;
			}

			if (y > static_cast<T>(0))
			{
				return pi;
			}

			if (y < static_cast<T>(0))
			{
				return -pi;
			}

			return fp_bits_t(y).is_neg() ? -pi : pi;
		}

		if (CCM_UNLIKELY(gen::isinf_gen(y)))
		{
			const T pi_over_2 = static_cast<T>(numbers::pi_v<T>) / static_cast<T>(2);
			return fp_bits_t(y).is_neg() ? -pi_over_2 : pi_over_2;
		}

		if (CCM_UNLIKELY(x == static_cast<T>(0)))
		{
			const T pi_over_2 = static_cast<T>(numbers::pi_v<T>) / static_cast<T>(2);

			if (y > static_cast<T>(0))
			{
				return pi_over_2;
			}

			if (y < static_cast<T>(0))
			{
				return -pi_over_2;
			}

			if (fp_bits_t(x).is_neg())
			{
				const T pi = static_cast<T>(numbers::pi_v<T>);
				return fp_bits_t(y).is_neg() ? -pi : pi;
			}

			return y;
		}

		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			return extended::atan_finite(y, x);
		}

		const T ratio = y / x;
		T angle		  = atan_impl(ratio);

		if (x < static_cast<T>(0))
		{
			// Negative zero lies on the negative side of the branch cut.
			if (!fp_bits_t(y).is_neg())
			{
				return angle + static_cast<T>(numbers::pi_v<T>);
			}

			return angle - static_cast<T>(numbers::pi_v<T>);
		}

		return angle;
	}

	inline constexpr float acos_float(float x) noexcept
	{
		return acos_impl(x);
	}

	inline constexpr double acos_double(double x) noexcept
	{
		return acos_impl(x);
	}

	inline constexpr float asin_float(float x) noexcept
	{
		return asin_impl(x);
	}

	inline constexpr double asin_double(double x) noexcept
	{
		return asin_impl(x);
	}

	inline constexpr float atan_float(float x) noexcept
	{
		return atan_impl(x);
	}

	inline constexpr double atan_double(double x) noexcept
	{
		return atan_impl(x);
	}

	inline constexpr float atan2_float(float y, float x) noexcept
	{
		return atan2_impl(y, x);
	}

	inline constexpr double atan2_double(double y, double x) noexcept
	{
		return atan2_impl(y, x);
	}

} // namespace ccm::_internal::impl

/// \endcond
