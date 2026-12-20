/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Double sin/cos adapted from sincos_float_impl.hpp (LLVM-libc float core).

#pragma once

#include "../../../math/basic/__fma/builtin.hpp"
#include "../../config/arch/targets/x86.hpp"
#include "../../config/platform/darwin.hpp"
#include "../../predef/likely.hpp"
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"
#include "../../support/bits.hpp"
#include "../../support/fenv/rounding_mode.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/narrow_eval.hpp"
#include "../../support/fp/nearest_integer.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../support/multiply_add.hpp"
#include "../../support/poly_eval.hpp"
#include "../../types/double_double.hpp"
#include "../../types/sign.hpp"
#include "../accel/simd.hpp"
#include "sincos_double_data.hpp"
#include "sincos_payne_hanek.hpp"

#include <cstdint> // IWYU pragma: keep
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	namespace sincos_double_detail
	{
		using FPBits   = support::fp::FPBits<double>;
		namespace data = sincos_double_data;

		template <typename T>
		[[nodiscard]] bool use_builtin_sincos() noexcept
		{
#ifdef CCM_TARGET_PLATFORM_APPLE
	#ifdef CCM_TARGET_ARCH_X86_64
			if constexpr (std::is_same_v<T, double>)
			{
				return CCM_LIKELY(support::fenv::rounding_mode_is_round_to_nearest());
			}
	#endif
#endif
			return true;
		}

		template <typename T>
		constexpr T sincos_index(T scaled)
		{
			if constexpr (rt::SimdMath<T>::has_native_rounding)
			{
				if (!support::is_constant_evaluated())
				{
					return rt::SimdMath<T>::roundeven(scaled);
				}
			}

			return support::fp::nearest_integer(scaled);
		}

		// Scaling the split constants by four gives tangent its pi/2 reduction without rescaling x.
		template <unsigned Divisor = 8>
		constexpr unsigned sincos_range_reduction_small(double x, double & u, double * tail = nullptr)
		{
			constexpr double scale = 8.0 / Divisor;
			const double k		   = sincos_index(x * (data::EIGHT_OVER_PI / scale));

			const double residual	= support::multiply_add(k, data::MPI[0] * scale, x);
			const double correction = k * (data::MPI[1] * scale);
			if (CCM_UNLIKELY(FPBits::abs_value(residual) < 2.0 * FPBits::abs_value(correction)))
			{
				return sincos_ph::payne_hanek_reduce<Divisor>(x, u, tail);
			}

			// The first two split products are exact, even without FMA.
			u				= support::fp::narrow_eval(support::multiply_add(k, (data::MPI[1] + data::MPI[2]) * scale, residual));
			const double lo = support::multiply_add(k, data::MPI[2] * scale, (residual - u) + correction);
			if (tail != nullptr)
			{
				*tail = lo;
			}
			else if constexpr (Divisor == 8)
			{
				u += lo;
			}

			return static_cast<unsigned>(static_cast<int>(k));
		}

		struct PolynomialValues
		{
			double sine;
			double cosine;
		};

		template <typename Pack>
		[[nodiscard]] PolynomialValues packed_polynomials(double y_sq) noexcept
		{
			static_assert(Pack::lanes == 2);
			const auto coefficient = [](unsigned i)
			{
				const double pair[]{data::SIN_POLY[i], data::COS_POLY[i]};
				return Pack::load(pair);
			};

			const auto tails = support::polyeval(Pack::splat(y_sq), coefficient(1), coefficient(2), coefficient(3), coefficient(4), coefficient(5));
			double values[2]{};
			tails.store(values);
			return {values[0], values[1]};
		}

		template <typename Pack = simd::NativePack<double>>
		[[nodiscard]] constexpr PolynomialValues polynomials(double y_sq) noexcept
		{
			if constexpr (Pack::lanes == 2 && Pack::has_fma == builtin::target_cpu_has_fma)
			{
				if (!support::is_constant_evaluated())
				{
					return packed_polynomials<Pack>(y_sq);
				}
			}

			const auto sp = support::polyeval(y_sq, data::SIN_POLY[1], data::SIN_POLY[2], data::SIN_POLY[3], data::SIN_POLY[4], data::SIN_POLY[5]);
			const auto cp = support::polyeval(y_sq, data::COS_POLY[1], data::COS_POLY[2], data::COS_POLY[3], data::COS_POLY[4], data::COS_POLY[5]);
			return {sp, cp};
		}

		template <bool IsSin>
		constexpr double sincos_eval(double x)
		{
			FPBits xbits(x);
			const std::uint64_t x_abs = support::bit_cast<std::uint64_t>(x) & 0x7fff'ffff'ffff'ffffULL;

			// sin(+/-0) = +/-0, cos(+/-0) = 1. Returning x preserves the sign of a signed zero,
			// which the reconstruction below would otherwise flush to +0.
			if (x_abs == 0)
			{
				return IsSin ? x : 1.0;
			}

			if (x_abs <= FPBits(0x1p-27).uintval())
			{
				return IsSin ? support::fp::round_with_small_correction(x, xbits.is_neg() ? types::Sign::POS : types::Sign::NEG)
							 : support::fp::round_with_small_correction(1.0, types::Sign::NEG);
			}

			double y{};
			unsigned k = 0;

			if (x_abs < 0x4130'0000'0000'0000ULL)
			{
				k = sincos_range_reduction_small(x, y);
			}
			else
			{
				if (CCM_UNLIKELY(x_abs >= 0x7ff0'0000'0000'0000ULL))
				{
					return support::fp::trig_nonfinite_result<double>(x);
				}

				k = sincos_ph::payne_hanek_reduce(x, y);
			}

			const double sin_k = data::SIN_K_PI_OVER_8[k];
			const double cos_k = data::SIN_K_PI_OVER_8[k + 4];

			const double y_sq = y * y;

			// sin(y) = y * (1 + y^2 (SIN_POLY[1] + y^2 (...))) and cos(y) = 1 + y^2 (COS_POLY[1] + ...),
			// evaluated by Horner. The double-precision coefficients keep |y| < pi/16 to ~2^-63
			// (sin) and ~2^-68 (cos), versus the float-grade two-term tails this replaced.
			const auto [sp, cp] = polynomials(y_sq);

			const double cos_tail = y_sq * cp;
			const double sin_tail = (y_sq * y) * sp;

			const auto reconstruct = [&](double a, double b, double a_lo, double b_lo)
			{
#ifdef CCM_MATH_HAS_SKIP_ACCURATE_PASS
				if (!support::is_constant_evaluated())
				{
					return a + (b * y + (a * cos_tail + b * sin_tail));
				}
#endif

				const double by	  = b * y;
				const auto sum	  = types::two_sum(a, by);
				const double tail = types::exact_fma(b, y, -by) + sum.lo + a_lo + b_lo * y;
				return sum.hi + (tail + (a * cos_tail + b * sin_tail));
			};

			// The cos tail is in the else so it is discarded for the sin instantiation rather than
			// left as unreachable code, which MSVC rejects under /W4 (C4702).
			if constexpr (IsSin)
			{
				return reconstruct(sin_k, cos_k, data::SIN_K_PI_OVER_8_LO[k], data::SIN_K_PI_OVER_8_LO[k + 4]);
			}
			else
			{
				return reconstruct(cos_k, -sin_k, data::SIN_K_PI_OVER_8_LO[k + 4], -data::SIN_K_PI_OVER_8_LO[k]);
			}
		}

	} // namespace sincos_double_detail

	constexpr double sin_double_impl(double x)
	{
		return sincos_double_detail::sincos_eval<true>(x);
	}

	constexpr double cos_double_impl(double x)
	{
		return sincos_double_detail::sincos_eval<false>(x);
	}

} // namespace ccm::_internal::impl

/// \endcond

/// \cond CCMATH_INTERNAL
namespace ccm::_internal
{

	constexpr double sin_double(double num) noexcept
	{
		return impl::sin_double_impl(num);
	}

	constexpr double cos_double(double num) noexcept
	{
		return impl::cos_double_impl(num);
	}

} // namespace ccm::_internal

/// \endcond
