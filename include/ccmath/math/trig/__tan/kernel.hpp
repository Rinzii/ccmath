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

#include "../../../__internal/config/type_support.hpp"
#include "../../../__internal/math/trig/sincos_double_impl.hpp"
#include "../../../__internal/math/trig/sincos_payne_hanek.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/narrow_eval.hpp"
#include "../../../__internal/support/fp/nearest_integer.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/support/math_support.hpp"
#include "../../../__internal/support/multiply_add.hpp"
#include "../../../__internal/support/poly_eval.hpp"
#include "../../../__internal/types/big_int.hpp"
#include "../../../__internal/types/double_double.hpp"
#include "../../../__internal/types/dyadic_float.hpp"
#include "../../../__internal/types/number_pair.hpp"
#include "../../../__internal/types/sign.hpp"
#include "../../basic/__fma/builtin.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{
	namespace tan_detail
	{
		// Sollya fpminimax fit of r/tan(r) by 1 + r^2 C(r^2) on [2^-26, 0.785399].
		inline constexpr double COEFFS[]	= {-0x1.5555555555555p-2,
											   -0x1.6c16c16c16c17p-6,
											   -0x1.1566abc01151ep-9,
											   -0x1.d956c19c40b2ap-13,
											   -0x1.7e8d6de73bc53p-16,
											   -0x1.35dd5352a1c0ap-19,
											   -0x1.f63eb533bc58p-23,
											   -0x1.9717666681992p-26,
											   -0x1.49dcb031ba003p-29,
											   -0x1.0d08e127e3f93p-32,
											   -0x1.94a199b736b1p-36,
											   -0x1.f30854055d304p-39};
		inline constexpr double COEFFS_LO[] = {-0x1.5531cb3023e57p-56, 0x1.98c42040fe2cp-66, 0x1.2c11d6a0691c3p-63, -0x1.18530ba2d630dp-68};

		inline constexpr long double QUARTER_PI_SQ = 0x1.3bd3cc9be45de5a4adc4d9b30118p-1L;

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT128
		inline constexpr long double WIDE_COEFFS[] = {
			-0x1.5555555555555555555555555555p-2L,	-0x1.6c16c16c16c16c16c16c16c16c1ap-6L,	-0x1.1566abc011566abc011566abb3eep-9L,
			-0x1.d956c19c4041490eb2cd05b88f95p-13L, -0x1.7e8d6de77cf85d2abfaa070d9ca9p-16L, -0x1.35dd533d0578fed2b1d0f2c664a4p-19L,
			-0x1.f63ebe239ddb9960706ef79c9141p-23L, -0x1.971632f1f537df73ce1ecb569b44p-26L, -0x1.49f7ecf63183232ed88068f77d5p-29L,
			-0x1.0b762d5d096eb7c87b358031ffe5p-32L, -0x1.b19798405867ca9cb14e4c807e7fp-36L, -0x1.5f74de043ab3ff10a92d842dc86ep-39L,
			-0x1.1ce14191988678dc8b9b0194f601p-42L, -0x1.cdd474d0301fc5ec5753281cd02dp-46L, -0x1.76585c4976cf7331c990f5e8637dp-49L,
			-0x1.2f6f14fcad853e72cf8dee5a4416p-52L, -0x1.ebe019641fa0d212a6c21878779bp-56L, -0x1.8f115a4a8dbebdbf501e83b4ef47p-59L,
			-0x1.405ace0ebeef3c2fd8b69df0ec02p-62L, -0x1.1707a32c7275a1246fae64a33d51p-65L, -0x1.1df432e7a420def0cdabe540c70cp-69L,
			-0x1.50d0a7dba8d9e777322f2bba08d4p-71L};
		inline constexpr long double WIDE_COEFFS_LO[] = {-0x1.54beb7a42924581b451b504bb146p-116L,
														 0x1.07b24290a6cbf1f01c5574e8d588p-122L,
														 -0x1.84805a8af77990a09359ee8de326p-123L,
														 -0x1.d567a67b4cadb72f427aca201bb7p-127L};
#endif

		template <typename T>
		constexpr T residual(T a, T b, T offset) noexcept
		{
			if constexpr (std::is_same_v<T, double> && builtin::target_cpu_has_fma)
			{
				return types::exact_fma(a, b, offset);
			}
			else
			{
				// Truncating both significands keeps the leading product exact in every rounding mode.
				using Bits			= support::fp::FPBits<T>;
				constexpr auto mask = support::mask_trailing_zeros<typename Bits::storage_type, (std::numeric_limits<T>::digits + 1) / 2>();
				const T a_hi		= Bits(Bits(a).uintval() & mask).get_val();
				const T b_hi		= Bits(Bits(b).uintval() & mask).get_val();
				return (a_hi * b_hi + offset) + (a_hi * (b - b_hi) + (a - a_hi) * b);
			}
		}

		template <typename T, typename Eval>
		constexpr T round_quotient(Eval hi, Eval lo) noexcept
		{
			const T value = support::fp::narrow_eval(static_cast<T>(hi + lo));
			if (support::is_constant_evaluated() && support::fenv::constant_eval_rounding_mode() != CCM_FE_TONEAREST)
			{
				const Eval error = (hi - static_cast<Eval>(value)) + lo;
				if (error != 0)
				{
					return support::fp::round_with_small_correction(value, support::fp::FPBits<Eval>(error).sign());
				}
			}

			return value;
		}

		template <typename T>
		constexpr T refine(T num) noexcept
		{
			using types::Sign;
			namespace ph			= _internal::impl::sincos_ph;
			constexpr bool wide		= std::numeric_limits<T>::digits > 64;
			constexpr int precision = wide ? 256 : 192;
			using Real				= types::DyadicFloat<precision>;
			using Mantissa			= typename Real::mantissa_type;

			const support::fp::FPBits<T> bits(num);
			bool negative = bits.is_neg();
			bool invert	  = false;
			Real angle{};
			if (bits.get_exponent() < -1)
			{
				angle = Real{negative ? -num : num};
			}
			else
			{
				constexpr int width = wide ? 384 : 256;
				auto fraction		= ph::half_pi_product<width>(bits);
				invert				= (ph::center_fraction<2>(fraction, negative) & 1U) != 0;
				const int leading	= support::countl_zero(fraction);
				const auto mantissa = static_cast<Mantissa>((fraction << leading) >> (width - precision));
				const Real quadrant_fraction{Sign::POS, 4 - precision - leading, mantissa};
				constexpr types::UInt<256> pi_bits{{0x020bbea63b139b22ULL, 0x29024e088a67cc74ULL, 0xc4c6628b80dc1cd1ULL, 0xc90fdaa22168c234ULL}};
				constexpr Real half_pi{Sign::POS, 1 - precision, static_cast<Mantissa>(pi_bits >> (256 - precision))};
				angle = quick_mul(quadrant_fraction, half_pi);
			}

			// Evaluate Lambert's continued fraction backwards so only the final quotient needs a reciprocal.
			const auto square = quick_mul(angle, angle);
			Real previous{};
			Real denominator = 1.0;
			for (int odd = wide ? 55 : 43; odd > 0; odd -= 2)
			{
				const auto next = quick_sub(quick_mul(Real{static_cast<double>(odd)}, denominator), quick_mul(square, previous));
				previous		= denominator;
				denominator		= next;
			}

			const auto numerator = quick_mul(angle, previous);
			auto quotient		 = quick_mul(invert ? denominator : numerator, approx_reciprocal(invert ? numerator : denominator));
			quotient.sign		 = negative != invert ? Sign::NEG : Sign::POS;
			// At runtime the conversion follows hardware rounding even when fenv queries are disabled.
			return support::is_constant_evaluated() ? quotient.template generic_as<T, false>() : support::fp::narrow_eval(static_cast<T>(quotient));
		}

		template <typename T, typename Eval>
		constexpr T round_or_refine(T num, Eval r, Eval q, Eval q_lo) noexcept
		{
			// Allow for double rounding when an x87 sum lands on a binary64 midpoint.
			using Bits					  = support::fp::FPBits<Eval>;
			constexpr int digits		  = std::numeric_limits<T>::digits;
			constexpr bool extended_sum	  = digits == 53 && support::fp::has_excess_precision<double>;
			constexpr Eval relative_error = digits > 64 ? 0x1p-125 : (extended_sum ? 0x1p-63 : 0x1p-70);

			// Near a multiple of pi/2, leading zeros consume some of the 124 fraction bits.
			const bool near_multiple = digits == 53 && Bits(r).get_exponent() < -53;
			const Eval radius		 = Bits::abs_value(q) * (near_multiple ? 0x1p-59 : relative_error);

			// Scaling q gives a double addition the spacing of x87 until its exponent changes.
			constexpr int shift = digits - std::numeric_limits<Eval>::digits;
			const Eval scaled	= q / static_cast<Eval>(1U << shift);
			const Eval lower	= round_quotient<Eval>(scaled, q_lo - radius);
			const Eval upper	= round_quotient<Eval>(scaled, q_lo + radius);
			if (CCM_UNLIKELY(lower != upper || (shift != 0 && Bits(lower).get_exponent() != Bits(scaled).get_exponent())))
			{
				return refine(num);
			}

			if constexpr (shift != 0)
			{
				return round_quotient<T>(static_cast<T>(q), static_cast<T>(q_lo));
			}
			else
			{
				return static_cast<T>(lower);
			}
		}

#ifdef CCM_TYPES_HAS_INT128
		CCM_ALWAYS_INLINE constexpr types::DoubleDouble fixed_scaled_cotangent(double r) noexcept
		{
			using Bits = support::fp::FPBits<double>;
			using Word = types::UInt<64>;

			// Sollya fit of 1 - r/tan(r) with 128 fractional bits for r^2 and r^4, then 72.
			constexpr types::UInt<128> first{{0x31ade4c841a00fe0ULL, 0x5555555555555555ULL}};
			constexpr types::UInt<128> second{{0xa559bd53a08e0a6eULL, 0x05b05b05b05b05bfULL}};
			constexpr std::uint64_t coefficients[] = {0x8ab355e008a8ec15ULL,
													  0x0ddebbc99aa3635cULL,
													  0x0166a8f2bd84141aULL,
													  0x0024500bba491f3fULL,
													  0x0003adb61736d3bfULL,
													  0x00005f6a0c0f9160ULL,
													  0x000009a8f0b96f2eULL,
													  0x000000fd6fed008aULL,
													  0x00000016e20e75deULL,
													  0x00000003e62cabe5ULL};

			// Keep the conversion in signed range to avoid a spurious FE_INVALID on x86.
			const Word magnitude{static_cast<std::int64_t>(Bits::abs_value(r) * 0x1p63)};
			const auto square	  = magnitude.ful_mul(magnitude) << 2;
			const std::uint64_t z = square[1];
			const auto z_sq		  = types::multiword::mul2(z, z)[1];

			constexpr auto last = std::extent_v<decltype(coefficients)> - 1;
			std::uint64_t odd	= coefficients[last - 1];
			std::uint64_t even	= coefficients[last];
			for (std::size_t i = last - 1; i > 0; i -= 2)
			{
				odd	 = coefficients[i - 2] + types::multiword::mul2(z_sq, odd)[1];
				even = coefficients[i - 1] + types::multiword::mul2(z_sq, even)[1];
			}

			// The tail has 64 + 72 fractional bits before alignment with the leading terms.
			const auto tail		 = Word{z}.ful_mul(Word{odd}) + Word{z_sq}.ful_mul(Word{even});
			const auto quadratic = second + (tail >> 8);
			const auto offset	 = square.quick_mul_hi(first + square.quick_mul_hi(quadratic));

			// Each step below 1 here is 2^-53. Keep the next 53 bits in lo.
			const auto hi = Bits(Bits::one().uintval() - (offset[1] >> 11)).get_val();
			const auto lo = ((offset[1] & support::mask_trailing_ones<std::uint64_t, 11>()) << 42) | (offset[0] >> 22);
			return {hi, -static_cast<double>(lo) * 0x1p-106};
		}
#elif !defined(CCMATH_TARGET_CPU_HAS_FMA)
		struct CotangentExpansion
		{
			double center{};
			double hi[3]{};
			double lo[12]{};
		};

		// Expand the Sollya polynomial about k/32 through degree eleven.
		[[nodiscard]] constexpr CotangentExpansion expand_cotangent(int index) noexcept
		{
			using types::DoubleDouble;
			const auto add_product = [](double scale, DoubleDouble a, DoubleDouble b) constexpr noexcept
			{
				const auto product = types::dekker_mult(a.hi, scale);
				const auto sum	   = types::two_sum(product.hi, b.hi);
				return DoubleDouble{sum.hi, (sum.lo + product.lo) + (b.lo + scale * a.lo)};
			};

			const double center			 = static_cast<double>(index) / 32.0;
			constexpr std::size_t degree = std::extent_v<decltype(COEFFS)>;
			constexpr std::size_t split	 = std::extent_v<decltype(COEFFS_LO)>;
			constexpr std::size_t count	 = std::extent_v<decltype(CotangentExpansion::lo)>;

			DoubleDouble shifted[count]{{COEFFS[degree - 1], 0.0}};
			for (std::size_t i = degree; i > 0; --i)
			{
				const double offset = center * center - (i == split + 1 ? static_cast<double>(QUARTER_PI_SQ) : 0.0);
				const DoubleDouble term{i == 1 ? 1.0 : COEFFS[i - 2], i > 1 && i <= split + 1 ? COEFFS_LO[i - 2] : 0.0};

				for (std::size_t j = count - 1; j > 0; --j)
				{
					const auto lower = j > 1 ? shifted[j - 2] : DoubleDouble{};
					// Terms above the cubic carry a factor of at most (1/64)^4.
					if (j >= 4)
					{
						shifted[j].hi = (offset * shifted[j].hi + 2.0 * center * shifted[j - 1].hi) + lower.hi;
						continue;
					}

					const auto linear = add_product(2.0 * center, shifted[j - 1], lower);
					shifted[j]		  = add_product(offset, shifted[j], linear);
				}

				shifted[0] = add_product(offset, shifted[0], term);
			}

			// Retain 31 and 9 fractional bits so the high quadratic is exact on the 2^-22 grid.
			CotangentExpansion poly{
				center,
				{shifted[0].hi, support::fp::nearest_integer(shifted[1].hi * 0x1p31) * 0x1p-31, support::fp::nearest_integer(shifted[2].hi * 0x1p9) * 0x1p-9},
				{}};

			for (std::size_t i = 0; i < count; ++i)
			{
				poly.lo[i] = (shifted[i].hi - (i < std::extent_v<decltype(poly.hi)> ? poly.hi[i] : 0.0)) + shifted[i].lo;
			}

			return poly;
		}

		// Give each center its own constexpr step budget.
		template <int Index>
		inline constexpr auto COTANGENT_ROW = expand_cotangent(Index);

		// Align each 128-byte row to keep paired loads within a page.
		alignas(128) inline constexpr CotangentExpansion COTANGENT[] = {
			COTANGENT_ROW<0>,  COTANGENT_ROW<1>,  COTANGENT_ROW<2>,	 COTANGENT_ROW<3>,	COTANGENT_ROW<4>,  COTANGENT_ROW<5>,  COTANGENT_ROW<6>,
			COTANGENT_ROW<7>,  COTANGENT_ROW<8>,  COTANGENT_ROW<9>,	 COTANGENT_ROW<10>, COTANGENT_ROW<11>, COTANGENT_ROW<12>, COTANGENT_ROW<13>,
			COTANGENT_ROW<14>, COTANGENT_ROW<15>, COTANGENT_ROW<16>, COTANGENT_ROW<17>, COTANGENT_ROW<18>, COTANGENT_ROW<19>, COTANGENT_ROW<20>,
			COTANGENT_ROW<21>, COTANGENT_ROW<22>, COTANGENT_ROW<23>, COTANGENT_ROW<24>, COTANGENT_ROW<25>};

		[[nodiscard]] CCM_ALWAYS_INLINE constexpr types::DoubleDouble local_scaled_cotangent(double r) noexcept
		{
			const double magnitude = support::fp::FPBits<double>::abs_value(r);
			const auto scaled	   = static_cast<std::int32_t>(magnitude * 0x1p22);
			const auto k		   = static_cast<std::size_t>((scaled + (1 << 16)) >> 17);
			const auto & poly	   = COTANGENT[k];

			const double coarse = static_cast<double>(scaled) * 0x1p-22;
			const double t		= magnitude - poly.center;
			const double t_hi	= coarse - poly.center;
			const double t_lo	= magnitude - coarse;
			const double slope	= poly.hi[1] + poly.hi[2] * t_hi;
			const double high	= poly.hi[0] + slope * t_hi;

			const auto & lo	  = poly.lo;
			const double t_sq = t * t;
			const double odd  = support::polyeval(t_sq, lo[3], lo[5], lo[7], lo[9], lo[11]);
			const double even = support::polyeval(t_sq, lo[2], lo[4], lo[6], lo[8], lo[10]);
			// Restore the difference between the high quadratic at t and at t_hi.
			const double low = (lo[0] + t * lo[1]) + t_lo * (slope + t * poly.hi[2]);

			return types::exact_add(high, low + t_sq * (even + t * odd));
		}
#endif

		template <typename Eval, std::size_t N, std::size_t M>
		constexpr types::NumberPair<Eval> scaled_cotangent(Eval r, const Eval (&coeff)[N], const Eval (&low)[M]) noexcept
		{
			constexpr Eval quarter_pi_sq = static_cast<Eval>(QUARTER_PI_SQ);

			// The two chains are independent until the low terms need compensation.
			const auto z	= r * r;
			const auto z_sq = z * z;
			Eval odd_tail	= coeff[N - 1];
			Eval even_tail	= coeff[N - 2];
			for (std::size_t i = N - 2; i > M; i -= 2)
			{
				odd_tail  = support::multiply_add(z_sq, odd_tail, coeff[i - 1]);
				even_tail = support::multiply_add(z_sq, even_tail, coeff[i - 2]);
			}

			Eval c = support::multiply_add(z, odd_tail, even_tail);
			Eval c_lo{};
			for (std::size_t i = M; i > 0; --i)
			{
				// The tail vanishes at the rounded square of pi/4, where its rounding error matters most.
				const Eval factor = i == M ? z - quarter_pi_sq : z;
				const Eval hi	  = support::multiply_add(factor, c, coeff[i - 1]);
				const Eval error  = residual(factor, c, coeff[i - 1] - hi) + low[i - 1];
				c_lo			  = support::multiply_add(factor, c_lo, error);

				c = hi;
			}

			const auto p	= support::multiply_add(z, c, Eval{1});
			const auto z_lo = residual(r, r, -z);

			// For p = r/tan(r) and z = r^2, dp/dz = -(1 + p (p - 1)/z)/2.
			const Eval dp_dz = static_cast<Eval>(-0.5) * support::multiply_add(p, c, Eval{1});
			const Eval p_lo	 = residual(z, c, Eval{1} - p) + support::multiply_add(z, c_lo, dp_dz * z_lo);
			return {p, p_lo};
		}

		template <typename T, typename Eval, std::size_t N, std::size_t M>
		constexpr T evaluate(T num, Eval r, Eval tail, unsigned k, const Eval (&coeff)[N], const Eval (&low)[M]) noexcept
		{
			types::NumberPair<Eval> p{};
#ifndef CCMATH_TARGET_CPU_HAS_FMA
			if constexpr (std::is_same_v<Eval, double>)
			{
	#ifdef CCM_TYPES_HAS_INT128
				p = fixed_scaled_cotangent(r);
	#else
				p = local_scaled_cotangent(r);
	#endif
			}
			else
#endif
			{
				p = scaled_cotangent(r, coeff, low);
			}

			// Odd quadrants need -cot(r). Put the sign on r before the division rounds.
			const bool invert	   = (k & 1U) != 0;
			const Eval numerator   = invert ? p.hi : r;
			const Eval denominator = invert ? -r : p.hi;
			const Eval reciprocal  = Eval{1} / denominator;
			const Eval q		   = support::fp::narrow_eval(numerator * reciprocal);
			const Eval rem		   = residual(-q, denominator, numerator);
			const auto correction  = support::multiply_add(invert ? Eval{1} : -q, p.lo, rem) * reciprocal;

			// Both tan and -cot have derivative 1 + q^2.
			const Eval q_lo = support::multiply_add(tail, support::multiply_add(q, q, Eval{1}), correction);
			return round_or_refine(num, r, q, q_lo);
		}

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
		constexpr long double tan_wide(support::fp::FPBits<long double> bits) noexcept
		{
			using Eval = std::conditional_t<std::numeric_limits<long double>::digits == 64, double, long double>;
			types::NumberPair<Eval> reduced{};
			unsigned k{};
			if (bits.get_exponent() < -1)
			{
	#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
				// Split the x87 significand exactly, independent of the rounding mode.
				const auto mantissa = static_cast<std::uint64_t>(bits.get_explicit_mantissa());
				auto scale			= support::fp::FPBits<double>::one(bits.sign());
				scale.set_biased_exponent(static_cast<std::uint64_t>(scale.exponent_bias + bits.get_exponent()));
				reduced.hi = static_cast<double>(mantissa >> 11) * 0x1p-52 * scale.get_val();
				reduced.lo = static_cast<double>(mantissa & 2047U) * 0x1p-63 * scale.get_val();
	#else
				reduced.hi = bits.get_val();
	#endif
			}
			else
			{
				namespace ph = _internal::impl::sincos_ph;
				k			 = ph::finish_reduction<2>(ph::half_pi_product<256>(bits), bits.is_neg(), reduced.hi, &reduced.lo);
			}

	#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
			return evaluate(bits.get_val(), reduced.hi, reduced.lo, k, COEFFS, COEFFS_LO);
	#else
			return evaluate(bits.get_val(), reduced.hi, reduced.lo, k, WIDE_COEFFS, WIDE_COEFFS_LO);
	#endif
		}
#endif
	} // namespace tan_detail

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T tan_gen(T num) noexcept
	{
		using Bits = support::fp::FPBits<T>;
		const Bits bits(num);
		constexpr int digits = std::numeric_limits<T>::digits;
		// Here tan(x) rounds to x in nearest mode but lies farther from zero for nonzero x.
		if (bits.get_exponent() < -(digits + 2) / 2)
		{
			constexpr T correction = std::numeric_limits<T>::epsilon() * static_cast<T>(0.125);
			if (!support::is_constant_evaluated() && digits <= 53 && bits.get_exponent() >= std::numeric_limits<T>::min_exponent + digits + 1)
			{
				return support::fp::narrow_eval(num * correction + num);
			}

			return support::fp::round_with_small_correction(num, bits.sign());
		}

		if (CCM_UNLIKELY(!bits.is_finite()))
		{
			return support::fp::trig_nonfinite_result<T>(num);
		}

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
		if constexpr (std::is_same_v<T, long double>)
		{
			return tan_detail::tan_wide(bits);
		}
		else
#endif
		{
			const double x = static_cast<double>(num);
			if constexpr (!builtin::target_cpu_has_fma && !std::is_same_v<T, float>)
			{
				if (bits.get_exponent() < -1)
				{
					return tan_detail::evaluate(num, x, 0.0, 0, tan_detail::COEFFS, tan_detail::COEFFS_LO);
				}
			}

			types::DoubleDouble reduced{};
			double * const tail = std::is_same_v<T, float> ? nullptr : &reduced.lo;
			unsigned k{};
			if (bits.get_exponent() < 22)
			{
				k = _internal::impl::sincos_double_detail::sincos_range_reduction_small<2>(x, reduced.hi, tail);
			}
			else
			{
				k = _internal::impl::sincos_ph::payne_hanek_reduce<2>(x, reduced.hi, tail);
			}

			if constexpr (std::is_same_v<T, float>)
			{
				// Nine terms of Lambert's continued fraction give two quartics in r^2.
				const double r			 = reduced.hi;
				const double z			 = r * r;
				const double numerator	 = r * support::polyeval(z, 34459425.0, -4729725.0, 135135.0, -990.0, 1.0);
				const double denominator = support::polyeval(z, 34459425.0, -16216200.0, 945945.0, -13860.0, 45.0);
				const double q			 = (k & 1U) != 0 ? denominator / -numerator : numerator / denominator;

				// The low 28 bits vanish at floats and their midpoints. Retry within 32 double ulps.
				constexpr auto mask		  = support::mask_trailing_ones<std::uint64_t, 28>();
				constexpr unsigned radius = 32;
				const auto low_bits		  = (support::fp::FPBits<double>(q).uintval() + radius) & mask;
				return tan_detail::round_quotient<float>(CCM_UNLIKELY(low_bits <= 2 * radius) ? tan_gen(x) : q, 0.0);
			}
			else
			{
				return tan_detail::evaluate(num, reduced.hi, reduced.lo, k, tan_detail::COEFFS, tan_detail::COEFFS_LO);
			}
		}
	}

} // namespace ccm::_internal::gen

/// \endcond
