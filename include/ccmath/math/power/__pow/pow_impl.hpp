/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code come from the LLVM Project under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/config/compiler/msvc.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/accel/scalar.hpp"
#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/attributes/const.hpp"
#include "../../../__internal/predef/attributes/never_inline.hpp"
#include "../../../__internal/predef/likely.hpp"   // IWYU pragma: keep
#include "../../../__internal/predef/unlikely.hpp" // IWYU pragma: keep
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/common_math_constants.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/nearest_integer.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/support/multiply_add.hpp"
#include "../../../__internal/support/poly_eval.hpp"
#include "../../../__internal/types/big_int.hpp"
#include "../../../__internal/types/double_double.hpp"
#include "../../../__internal/types/dyadic_float.hpp"
#include "../../../__internal/types/optional.hpp"
#include "../../../__internal/types/sign.hpp"
#include "../../../__internal/types/triple_double.hpp"
#include "../__sqrt/kernel.hpp"
#include "../__sqrt/policy.hpp"
#include "dyadic_rounding.hpp"
#include "powf_data.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen::impl
	{
		namespace internal::impl
		{
			namespace pow_kernel_detail
			{
				template <typename T>
				[[nodiscard]] constexpr T constexpr_range_result(bool overflow, types::Sign sign) noexcept
				{
					using Bits = support::fp::FPBits<T>;
					support::fenv::set_errno_if_required(ERANGE);
					const int mode	= support::fenv::constant_eval_rounding_mode();
					const bool away = sign.is_neg() ? mode == CCM_FE_DOWNWARD : mode == CCM_FE_UPWARD;
					if (overflow)
					{
						return mode == CCM_FE_TONEAREST || away ? Bits::inf(sign).get_val() : Bits::max_normal(sign).get_val();
					}

					return away ? Bits::min_subnormal(sign).get_val() : Bits::zero(sign).get_val();
				}

				template <typename T>
				[[nodiscard]] constexpr T negative_power_of_zero(support::fp::FPBits<T> exponent, bool negative) noexcept
				{
					if (exponent.is_finite())
					{
						support::fenv::report_error(ERANGE, CCM_FE_DIVBYZERO);
					}

					return support::fp::FPBits<T>::inf(negative ? types::Sign::NEG : types::Sign::POS).get_val();
				}

				template <cpp::size_t Tail, cpp::size_t N>
				[[nodiscard]] constexpr types::DoubleDouble compensated_horner(const types::DoubleDouble & x, const types::DoubleDouble (&coeffs)[N]) noexcept
				{
					double tail = coeffs[N - 1].hi;
					for (cpp::size_t i = N - 1; i > Tail; --i)
					{
						tail = support::multiply_add(x.hi, tail, coeffs[i - 1].hi);
					}

					types::DoubleDouble p{tail, 0.0};
					for (cpp::size_t i = Tail; i > 0; --i)
					{
						const auto & c	   = coeffs[i - 1];
						const auto product = types::quick_mult(x, p);
						const auto sum	   = types::exact_add(c.hi, product.hi);
						p				   = {sum.hi, sum.lo + (c.lo + product.lo)};
					}

					return p;
				}

				[[nodiscard]] constexpr bool uses_directed_constexpr_rounding() noexcept
				{
					return support::is_constant_evaluated() && support::fenv::constant_eval_rounding_mode() != CCM_FE_TONEAREST;
				}

				[[nodiscard]] constexpr double round_pair(const types::DoubleDouble & value) noexcept
				{
					if (uses_directed_constexpr_rounding())
					{
						return types::exact_fma(1.0, value.hi, value.lo);
					}

					return value.hi + value.lo;
				}

				// Order operands for Fast2Sum (exact_add), which requires |a| >= |b|.
				[[nodiscard]] constexpr types::DoubleDouble ordered_add(const types::DoubleDouble & a, const types::DoubleDouble & b) noexcept
				{
					using DoubleBits = support::fp::FPBits<double>;
					return DoubleBits(a.hi).get_biased_exponent() >= DoubleBits(b.hi).get_biased_exponent() ? types::add(a, b) : types::add(b, a);
				}

				[[nodiscard]] constexpr cpp::size_t second_index(double dx) noexcept
				{
					return static_cast<cpp::size_t>(support::fp::nearest_integer(support::multiply_add(dx, 0x1.0p14, 0x1.0p6)));
				}

				[[nodiscard]] constexpr types::DoubleDouble log2_correction(const types::TripleDouble & lr, cpp::size_t idx2,
																			const types::DoubleDouble & log2_1p) noexcept
				{
					// Lower-order parts of (e_x - log2(r1)) and -log2(r2). LOG2_R2_DD is stored {lo, hi}.
					const types::DoubleDouble log2_x_mid{lr.mid, lr.lo};
					const auto & lr2 = LOG2_R2_DD[idx2];
					const types::DoubleDouble log2_r2_dd{lr2.lo, lr2.hi};
					return ordered_add(types::add(log2_r2_dd, log2_x_mid), log2_1p);
				}

				template <typename T>
				CCM_ATTR_CONST constexpr int fraction_bits(support::fp::FPBits<T> bits) noexcept
				{
					using Bits = support::fp::FPBits<T>;

					const int zeros = support::countr_zero(bits.uintval() | Bits::exponent_mask);
					return static_cast<int>(Bits::fraction_length) - bits.get_exponent() - zeros;
				}
			} // namespace pow_kernel_detail

			using types::DoubleDouble;

			template <typename T>
			CCM_ATTR_CONST constexpr bool is_odd_integer(T val) noexcept
			{
				return pow_kernel_detail::fraction_bits(support::fp::FPBits<T>{val}) == 0;
			}

			template <typename T>
			CCM_ATTR_CONST constexpr bool is_integer(T val) noexcept
			{
				return pow_kernel_detail::fraction_bits(support::fp::FPBits<T>{val}) <= 0;
			}

			// Sollya fits the reduced logarithm at prec = 256 with fpminimax(log2(1+x)/x, 6, [|D...|], [-2^-8, 2^-7]). https://doi.org/10.1109/ARITH.2007.17
			inline constexpr double POW_LOG2_COEFFS[7] = {
				0x1.71547652b82fep0,
				-0x1.71547652b82e7p-1,
				0x1.ec709dc3b1fd5p-2,
				-0x1.7154766124215p-2,
				0x1.2776bd90259d8p-2,
				-0x1.ec586c6f3d311p-3,
				0x1.9c4775eccf524p-3,
			};

			// Sollya fits the fractional power at prec = 165 with fpminimax(2^(x/64), 5, [|1, D...|], [-2^-1, 2^-1]).
			inline constexpr double POW_EXP2_COEFFS[6] = {
				0x1p0,
				0x1.62e42fefa39efp-7,
				0x1.ebfbdff82a23ap-15,
				0x1.c6b08d7076268p-23,
				0x1.3b2ad33f8b48bp-31,
				0x1.5d870c4d84445p-40,
			};

			// At Sollya prec = 500, P = fpminimax(log2(1+x)/x, 5, [|DD...|], [-0x1.3ffcp-15, 0x1.3e3dp-15]) has estimated absolute error 0x1.8be5p-96.
			inline constexpr DoubleDouble POW_DD_LOG2P_COEFFS[6] = {
				DoubleDouble{0x1.71547652b82fep0, 0x1.777d0ffda25ep-56},
				DoubleDouble{-0x1.71547652b82fep-1, -0x1.777d101cf0a84p-57},
				DoubleDouble{0x1.ec709dc3a03fdp-2, 0x1.ce04b5140d867p-56},
				DoubleDouble{-0x1.71547652b82fbp-2, 0x1.137b47e635be5p-56},
				DoubleDouble{0x1.2776c516a92a2p-2, -0x1.b5a30b3bdb318p-58},
				DoubleDouble{-0x1.ec70af1929ca6p-3, 0x1.2d2fbd081e657p-57},
			};

			// At Sollya prec = 500, fpminimax(2^(x/64), 9, [|1,DD...|], [-0.5,0.5]) has estimated absolute error 2^-106.
			inline constexpr DoubleDouble POW_DD_EXP2_COEFFS[10] = {
				DoubleDouble{0x1p0, 0},
				DoubleDouble{0x1.62e42fefa39efp-7, 0x1.abc9e3b398024p-62},
				DoubleDouble{0x1.ebfbdff82c58fp-15, -0x1.5e43a5429bddbp-69},
				DoubleDouble{0x1.c6b08d704a0cp-23, -0x1.d33162491268fp-77},
				DoubleDouble{0x1.3b2ab6fba4e77p-31, 0x1.4fb32d240a14ep-86},
				DoubleDouble{0x1.5d87fe78a6731p-40, 0x1.e84e916be83ep-97},
				DoubleDouble{0x1.430912f86bfb8p-49, -0x1.9a447bfddc5e6p-103},
				DoubleDouble{0x1.ffcbfc588ded9p-59, -0x1.31a55719de47fp-113},
				DoubleDouble{0x1.62c034beb8339p-68, -0x1.0ba57164eb36bp-122},
				DoubleDouble{0x1.b5251ff97bee1p-78, -0x1.8483eabd9642dp-132},
			};

			// Sollya prec = 400, I = [-0x1.0000001p-1,0x1.0000001p-1], P = fpminimax(2^(x/64),[|1,...,6|],[|DD,D...|],I,absolute,floating,1).
			inline constexpr DoubleDouble POW_FAST_EXP2_C1 = {0x1.62e42fefa39efp-7, 0x1.b2c8c3348670cp-62};

			// sup(supnorm(P, 2^(x/64), I, absolute, 2^-20)) rounds up to 0x1.186596ce899a6p-71. https://doi.org/10.1016/j.tcs.2010.11.052
			inline constexpr double POW_FAST_EXP2_COEFFS[5] = {
				0x1.ebfbdff82c58fp-15,
				0x1.c6b08d70484c3p-23,
				0x1.3b2ab6fb65ee9p-31,
				0x1.5d881a759965cp-40,
				0x1.430bbfdbee33cp-49,
			};

			// Sollya and Gappa bound reconstruction error by 2^-64.249 and log2 error by 2^-68.676 before scaling by |64 y|.
			inline constexpr double POW_FAST_ERR_BASE	= 0x1.0p-64;
			inline constexpr double POW_FAST_ERR_PER_Y6 = 0x1.8p-69;

			// At this cutoff most intervals cross a rounding boundary. Going straight to double-double costs less.
			inline constexpr double POW_FAST_Y6_LIMIT = 0x1.0p+15;

			namespace pow_int_detail
			{
				using types::DoubleDouble;

				template <typename UInt>
				[[nodiscard]] CCM_ATTR_CONST constexpr UInt exact_square_root(UInt value) noexcept
				{
					if (value < 2)
					{
						return value;
					}

					const auto upper = UInt{1} << ((support::bit_width(value) + 1) / 2);
					const auto root	 = gen::internal::impl::integer_sqrt(value, upper);

					return root * root == value ? root : 0;
				}

				// For x = odd * 2^e, an exact subnormal requires e*y on the integer grid of the result format.
				template <typename T>
				[[nodiscard]] constexpr types::Optional<T> exact_tiny_power(support::fp::FPBits<T> x, T y) noexcept
				{
					using Bits	   = decltype(x);
					using Mantissa = cpp::conditional_t<(Bits::fraction_length < 64), cpp::uint64_t, typename Bits::storage_type>;

					const auto mant			 = static_cast<Mantissa>(x.get_explicit_mantissa());
					const int zeros			 = support::countr_zero(mant);
					const int e				 = x.get_explicit_exponent() - static_cast<int>(Bits::fraction_length) + zeros;
					constexpr int min_normal = cpp::numeric_limits<T>::min_exponent - 1;
					constexpr int min_scale	 = min_normal - static_cast<int>(Bits::fraction_length);
					if (e == 0 || Bits(y).abs().get_val() > static_cast<T>(-min_scale))
					{
						return {};
					}

					const Bits y_bits(y);
					const int k = static_cast<int>(Bits::fraction_length) - y_bits.get_explicit_exponent() -
								  support::countr_zero(static_cast<Mantissa>(y_bits.get_explicit_mantissa()));
					if (k > support::countr_zero(static_cast<unsigned>(e)))
					{
						return {};
					}

					const int scale = static_cast<int>(static_cast<T>(e) * y);
					if (scale < min_scale || scale >= min_normal)
					{
						return {};
					}

					Mantissa units = Mantissa{1} << (scale - min_scale);
					Mantissa odd   = mant >> zeros;
					if (odd == 1)
					{
						return Bits::create_value(types::Sign::POS, 0, static_cast<typename Bits::storage_type>(units)).get_val();
					}

					if (y < 0)
					{
						return {};
					}

					// Each factor of two in the denominator requires an exact square root of the odd part.
					for (int i = 0; i < k; ++i)
					{
						const auto root = exact_square_root(odd);
						if (root == 0)
						{
							return {};
						}

						odd = root;
					}

					const int numerator = scale / (e / (k > 0 ? 1 << k : 1));
					const auto limit	= ((Mantissa{1} << Bits::fraction_length) - 1) / odd;
					for (int i = 0; i < numerator; ++i)
					{
						if (units > limit)
						{
							return {};
						}

						units *= odd;
					}

					return Bits::create_value(types::Sign::POS, 0, static_cast<typename Bits::storage_type>(units)).get_val();
				}

				template <typename T>
				constexpr void check_range(T base, T exp, T result) noexcept
				{
					using Bits = support::fp::FPBits<T>;
					const Bits r(result);
					if ((r.is_inf() || r.get_biased_exponent() == 0) && !Bits(base).is_zero() && Bits(base).is_finite() && Bits(exp).is_finite() &&
						(!r.is_subnormal() || !exact_tiny_power(Bits(base), exp)))
					{
						support::fenv::set_errno_if_required(ERANGE);
					}
				}

				// Take the exact 2^k-th root of the odd factor for |y| = n/2^k. See Lauter and Lefèvre, https://doi.org/10.1109/TC.2008.202
				constexpr types::Optional<double> exact_dyadic_power(support::fp::FPBits<double> x, bool reciprocal, unsigned n, int k,
																	 cpp::uint64_t sign) noexcept
				{
					using Bits					= support::fp::FPBits<double>;
					constexpr int fraction_bits = Bits::fraction_length;
					const auto x_mant			= x.get_explicit_mantissa();
					const int x_zeros			= support::countr_zero(x_mant);
					const int e					= x.get_explicit_exponent() - fraction_bits + x_zeros;
					const int magnitude			= e < 0 ? -e : e;
					if ((magnitude & ((1 << k) - 1)) != 0)
					{
						return {};
					}

					int scale = (magnitude >> k) * ((e < 0) != reciprocal ? -static_cast<int>(n) : static_cast<int>(n));
					if (scale < -1075 || scale > 1023)
					{
						return {};
					}

					auto root				  = x_mant >> x_zeros;
					cpp::uint64_t significand = 1;
					if (root != 1)
					{
						// A reciprocal with an odd factor greater than one is not dyadic. Neither 3^64 nor 3^35 fits in 54 bits.
						if (reciprocal || k > 5 || n > 34)
						{
							return {};
						}

						for (int i = 0; i < k; ++i)
						{
							// Truncating a noninteger root would raise inexact before the shortcut declines.
							root = exact_square_root(root);
							if (root == 0)
							{
								return {};
							}
						}

						significand = root;
						if (n > 1)
						{
							// Pair factors only when the square fits the 54-bit midpoint significand.
							constexpr auto max_significand = (cpp::uint64_t{1} << (fraction_bits + 2)) - 1;
							if (root >= (cpp::uint64_t{1} << ((fraction_bits + 2) / 2)))
							{
								return {};
							}

							const auto square = root * root;
							const auto limit  = max_significand / square;
							significand		  = (n & 1U) != 0 ? root : square;
							for (unsigned i = 2; i < n; i += 2)
							{
								if (significand > limit)
								{
									return {};
								}

								significand *= square;
							}
						}
					}

					const int width = support::bit_width(significand);
					if (scale + width > 1024)
					{
						return {};
					}

					if (scale == -1075 || width == fraction_bits + 2)
					{
						// The odd significand is halfway between adjacent multiples of 2^(scale + 1).
						significand >>= 1;
						switch (support::fenv::get_rounding_mode())
						{
						case CCM_FE_TONEAREST: significand += significand & 1U; break;
						case CCM_FE_UPWARD	 : significand += sign == 0; break;
						case CCM_FE_DOWNWARD : significand += sign != 0; break;
						default				 : break;
						}

						if (significand < Bits::min_normal().uintval())
						{
							support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
							return Bits(sign | significand).get_val();
						}

						support::fenv::raise_except_if_required(CCM_FE_INEXACT);
						++scale;
					}
					else if (scale + width <= -1022)
					{
						return Bits(sign | (significand << (scale + 1074))).get_val();
					}

					const double value = static_cast<double>(significand);
					return _internal::impl::ldexp_impl(sign == 0 ? value : -value, scale);
				}

				constexpr DoubleDouble two_prod(double a, double b) noexcept
				{
					if (support::is_constant_evaluated() && support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST &&
						types::exact_fma_ct_product_in_range(types::exact_fma_ct_exponent(a), types::exact_fma_ct_exponent(b)))
					{
						return types::dekker_mult(a, b);
					}

					const double hi = a * b;

					// ReSharper disable once CppRedundantQualifier
					const double lo = types::exact_fma(a, b, -hi);
					return DoubleDouble{hi, lo};
				}

				constexpr DoubleDouble mul(const DoubleDouble & a, const DoubleDouble & b) noexcept
				{
					// The first set bit only needs to normalize the factor.
					if (support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST && a.hi == 1.0 && a.lo == 0.0)
					{
						return types::exact_add(b.hi, b.lo);
					}

					const DoubleDouble p = two_prod(a.hi, b.hi);

					// ReSharper disable CppRedundantQualifier
					const double t1 = types::exact_fma(a.hi, b.lo, p.lo);
					const double t2 = types::exact_fma(a.lo, b.hi, t1);

					return types::exact_add(p.hi, t2);

					// ReSharper enable CppRedundantQualifier
				}

				constexpr DoubleDouble square(const DoubleDouble & factor) noexcept
				{
					// Combining the two cross terms saves a software FMA but slows the hardware loop.
					if (!support::is_constant_evaluated() || support::fenv::configured_rounding_mode != CCM_FE_TONEAREST)
					{
						return mul(factor, factor);
					}

					const DoubleDouble p = two_prod(factor.hi, factor.hi);
					if (factor.lo == 0.0)
					{
						return p;
					}

					return types::exact_add(p.hi, types::exact_fma(2.0 * factor.hi, factor.lo, p.lo));
				}

				constexpr DoubleDouble ipow(DoubleDouble factor, cpp::uint64_t e) noexcept
				{
					DoubleDouble result{1.0, 0.0};
					while (e > 0U)
					{
						if ((e & 1U) != 0U)
						{
							result = mul(result, factor);
						}

						e >>= 1U;
						if (e > 0U)
						{
							factor = mul(factor, factor);
						}
					}

					return result;
				}

				constexpr DoubleDouble ipow(double base, cpp::uint64_t e) noexcept
				{
					return ipow(DoubleDouble{base, 0.0}, e);
				}

				[[nodiscard]] constexpr double positive_sqrt(double x) noexcept
				{
					return support::is_constant_evaluated() ? _internal::gen::sqrt_gen(x) : rt::sqrt_rt(x);
				}

				// Scale tiny inputs before the Newton step so the squared seed and its residual stay representable.
				constexpr DoubleDouble dd_sqrt(double x) noexcept
				{
					double mult = 1.0;
					if (x < 0x1.0p-918)
					{
						x *= 0x1.0p512;
						mult = 0x1.0p-256;
					}
					else if (x >= 0x1.0p1023)
					{
						x *= 0.25;
						mult = 2.0;
					}

					const double s0		  = positive_sqrt(x);
					const DoubleDouble sq = two_prod(s0, s0);
					const double e		  = (x - sq.hi) - sq.lo; // x - s0^2 (exact)
					const double corr	  = e / (2.0 * s0);

					return types::exact_add(s0 * mult, corr * mult);
				}

				// Refine the reciprocal of p.hi + p.lo with two Newton steps.
				constexpr double reciprocal(const DoubleDouble & p) noexcept
				{
					using FPBits_t			   = support::fp::FPBits<double>;
					const DoubleDouble divisor = types::exact_add(p.hi, p.lo);
					const double r0			   = 1.0 / divisor.hi;
					const FPBits_t r0_bits(r0);
					if (r0 == 0.0 || !r0_bits.is_finite())
					{
						return r0;
					}

					// Directed constexpr rounding needs refinement even when the low word is zero.
					if (divisor.lo == 0.0 && !pow_kernel_detail::uses_directed_constexpr_rounding())
					{
						return r0;
					}

					// Fuse the residual and update to retain the low word through both Newton steps.
					auto refine = [&divisor](double r) constexpr noexcept
					{
						const DoubleDouble pr = two_prod(divisor.hi, r);
						const double err_hi	  = (1.0 - pr.hi) - pr.lo;
						const double err	  = types::exact_fma(-divisor.lo, r, err_hi);
						return types::exact_fma(r, err, r);
					};

					return refine(refine(r0));
				}

				// The value is (mantissa.hi + mantissa.lo) * 2^exp2. Eight squarings from [1, 2) keep the high word below 2^257.
				struct ScaledPow
				{
					DoubleDouble mantissa;
					long exp2;
				};

				constexpr void scaled_pow_renormalize(ScaledPow & v) noexcept
				{
					using Bits		   = support::fp::FPBits<double>;
					const int e		   = Bits(v.mantissa.hi).get_exponent();
					const double scale = Bits(static_cast<cpp::uint64_t>(Bits::exponent_bias - e) << Bits::fraction_length).get_val();
					v.mantissa.hi *= scale;
					v.mantissa.lo *= scale;
					v.exp2 += e;
				}

				// Scaling both limbs by the same power of two preserves the low word from dd_sqrt.
				constexpr ScaledPow load_scaled(const DoubleDouble & base) noexcept
				{
					const int e = static_cast<int>(support::fp::FPBits<double>(base.hi).get_biased_exponent()) - support::fp::FPBits<double>::exponent_bias;
					return ScaledPow{DoubleDouble{_internal::impl::ldexp_impl(base.hi, -e), _internal::impl::ldexp_impl(base.lo, -e)}, static_cast<long>(e)};
				}

				constexpr ScaledPow ipow_scaled(ScaledPow factor, cpp::uint64_t e) noexcept
				{
					ScaledPow result{DoubleDouble{1.0, 0.0}, 0};
					unsigned squarings = 0;
					while (e > 0U)
					{
						if ((e & 1U) != 0U)
						{
							result.mantissa = mul(result.mantissa, factor.mantissa);
							result.exp2 += factor.exp2;
						}

						e >>= 1U;
						if (e == 0U)
						{
							break;
						}

						factor.mantissa = square(factor.mantissa);
						factor.exp2 += factor.exp2;
						if (++squarings == 8)
						{
							scaled_pow_renormalize(factor);
							scaled_pow_renormalize(result);
							squarings = 0;
						}
					}

					scaled_pow_renormalize(result);
					return result;
				}

				constexpr ScaledPow ipow_scaled(double base, cpp::uint64_t e) noexcept
				{
					return ipow_scaled(load_scaled(DoubleDouble{base, 0.0}), e);
				}

				constexpr ScaledPow ipow_scaled(const DoubleDouble & base, cpp::uint64_t e) noexcept
				{
					return ipow_scaled(load_scaled(base), e);
				}

				// In units of 2^-1074, compare lo with the distance from hi to each rounding boundary.
				constexpr double round_subnormal_units(double hi, double lo, bool neg, int mode) noexcept
				{
					auto units			= static_cast<cpp::int64_t>(hi + lo);
					const double offset = static_cast<double>(units) - hi;

					if (mode == CCM_FE_TONEAREST)
					{
						const bool odd	   = (units & 1) != 0;
						const double upper = offset + 0.5;
						const double lower = offset - 0.5;
						if (lo > upper || (lo == upper && odd))
						{
							++units;
						}
						else if (lo < lower || (lo == lower && odd))
						{
							--units;
						}
					}
					else if (neg ? mode == CCM_FE_DOWNWARD : mode == CCM_FE_UPWARD)
					{
						units += lo > offset;
					}
					else
					{
						units -= lo < offset;
					}

					constexpr auto normal_units = cpp::int64_t{1} << support::fp::FPBits<double>::fraction_length;
					if (units == normal_units)
					{
						const double distance = static_cast<double>(normal_units) - hi;
						if (mode == CCM_FE_TONEAREST ? lo < distance - 0.25 : lo <= distance - 0.5)
						{
							support::fenv::raise_except_if_required(CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
						}
					}

					// The rounded count is already the binary64 encoding. Win32 can convert integer zero to -0 when rounding downward.
					const double magnitude = support::bit_cast<double>(static_cast<cpp::uint64_t>(units));
					return neg ? -magnitude : magnitude;
				}

				[[nodiscard]] constexpr double scale_power(double x, long exp2) noexcept
				{
					using Bits = support::fp::FPBits<double>;

					// ReSharper disable once CppRedundantBooleanExpressionArgument
					if (support::is_constant_evaluated() && exp2 + Bits(x).get_exponent() >= 1024)
					{
						return pow_kernel_detail::constexpr_range_result<double>(true, Bits(x).sign());
					}

					return _internal::impl::ldexp_impl(x, static_cast<int>(exp2));
				}

				// Round subnormals directly in units of 2^-1074 to avoid double rounding.
				constexpr double reconstruct_scaled(const DoubleDouble & mant, long exp2, int mode) noexcept
				{
					if (exp2 < -1075)
					{
						return support::fp::underflow_result<double>(support::fp::FPBits<double>(mant.hi).sign());
					}

					// When the high word scales to the smallest normal, the low word can still put the result below it.
					if (exp2 > -1022 || (exp2 == -1022 && support::fp::FPBits<double>(mant.hi).abs().get_val() > 1.0))
					{
						const double collapsed = pow_kernel_detail::round_pair(mant);
						return scale_power(collapsed, exp2);
					}

					const bool neg		= mant.hi < 0.0;
					const double abs_hi = neg ? -mant.hi : mant.hi;
					const double abs_lo = neg ? -mant.lo : mant.lo;
					const long shift	= exp2 + 1074; // bring the 2^-1074 grid to the unit
					return round_subnormal_units(
						_internal::impl::ldexp_impl(abs_hi, static_cast<int>(shift)), _internal::impl::ldexp_impl(abs_lo, static_cast<int>(shift)), neg, mode);
				}

				constexpr double reconstruct_scaled(const ScaledPow & power, double inverse) noexcept
				{
					using Bits			= support::fp::FPBits<double>;
					const double scaled = scale_power(inverse, -power.exp2);
					if (Bits(scaled).abs().uintval() != Bits::min_normal().uintval())
					{
						return scaled;
					}

					// The division residual gives the side of the tie when the reciprocal rounds to a subnormal midpoint.
					const auto & p			   = power.mantissa;
					const DoubleDouble product = two_prod(p.hi, inverse);
					const double residual	   = types::exact_fma(-p.lo, inverse, (1.0 - product.hi) - product.lo);
					const auto q			   = load_scaled({inverse, inverse * residual});
					return reconstruct_scaled(q.mantissa, q.exp2 - power.exp2, support::fenv::get_rounding_mode());
				}

				// Comparing x times each squared rounding boundary with one takes at most 161 bits.
				constexpr double cr_rsqrt(double x, int mode) noexcept
				{
					const support::fp::FPBits<double> bits(x);
					const double seed = 1.0 / positive_sqrt(x);

					return round_small_dyadic<1, 2>(bits.get_explicit_mantissa(), bits.get_explicit_exponent(), -1, 2, seed, mode);
				}
			} // namespace pow_int_detail

			template <typename T>
			[[nodiscard]] constexpr types::DyadicFloat<256> pow_wide_value(T mantissa, int exponent, T y, int scale, cpp::uint64_t sign) noexcept
			{
				using Wide = types::DyadicFloat<256>;
				constexpr Wide ln2{
					types::Sign::POS, -256, types::UInt<256>{{0x8a0d175b8baafa2bULL, 0x40f343267298b62dULL, 0xc9e3b39803f2f6afULL, 0xb17217f7d1cf79abULL}}};

				if (mantissa >= 1.5)
				{
					mantissa *= 0.5;
					++exponent;
				}

				const auto offset = multiply_add(Wide{static_cast<double>(exponent)}, Wide{y}, Wide{-static_cast<double>(scale)});
				auto remainder	  = quick_mul(offset, ln2);
				if (mantissa != 1.0)
				{
					const auto z	  = quick_mul(Wide{mantissa - 1.0}, approx_reciprocal(quick_add(Wide{mantissa}, Wide{1.0})));
					const auto square = quick_mul(z, z);
					auto term		  = z;
					auto sum		  = z;
					for (unsigned k = 3; k <= 113; k += 2)
					{
						term = quick_mul(term, square);
						if (term.exponent < z.exponent - 256)
						{
							break;
						}

						auto quotient = term;
						quotient.mantissa.div_uint_half_times_pow_2(k, 0);
						sum = quick_add(sum, quotient.normalize());
					}

					remainder = multiply_add(Wide{2.0 * y}, sum, remainder);
				}

				const bool tiny		= remainder.mantissa.is_zero() || remainder.get_unbiased_exponent() < -32;
				const int squarings = tiny ? 0 : 16;
				const auto reduced	= mul_pow_2(remainder, -squarings);
				Wide power{1.0};
				for (unsigned k = tiny ? 7U : 16U; k > 0; --k)
				{
					power = quick_mul(power, reduced);
					power.mantissa.div_uint_half_times_pow_2(k, 0);
					power = quick_add(Wide{1.0}, power.normalize());
				}

				for (int i = 0; i < squarings; ++i)
				{
					power = quick_mul(power, power);
				}

				power.exponent += scale;
				return sign == 0 ? power : -power;
			}

			template <typename T = double>
			[[nodiscard]] constexpr T pow_wide(double mantissa, int exponent, double y, int scale, cpp::uint64_t sign,
											   [[maybe_unused]] bool final_rounding = true) noexcept
			{
				const auto power = pow_wide_value(mantissa, exponent, y, scale, sign);
#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
				if (final_rounding)
				{
					using Bits					  = support::fp::FPBits<T>;
					constexpr int error_log2_ulps = 32;
					const types::DyadicFloat<256> error{types::Sign::POS, power.exponent + error_log2_ulps, types::UInt<256>{1}};
					const Bits lower(quick_sub(power, error).generic_as<T, false>());
					const Bits upper(quick_add(power, error).generic_as<T, false>());
					if (CCM_UNLIKELY(lower.uintval() != upper.uintval()))
					{
						const auto base = _internal::impl::ldexp_impl(sign == 0 ? mantissa : -mantissa, exponent);
						support::fenv::rounding_failure(cpp::is_same_v<T, float> ? "powf" : "pow", base, y);
					}
				}
#endif

				return power.generic_as<T, true>();
			}

			// Carry both words through reconstruction because a large binary64 exponent can amplify the low bits of log2(x).
			constexpr double pow_double_double(unsigned idx_x, double dx, double m_x, double e_x, double y6, cpp::uint64_t sign, double scale,
											   bool final_rounding) noexcept // NOLINT(bugprone-exception-escape)
			{
				using FPBits_t = support::fp::FPBits<double>;

				// Keep both words of (1 + dx) * R2[idx2] to reduce dx2 to [-0x1.3ffcp-15, 0x1.3e3dp-15].
				const auto idx2				   = pow_kernel_detail::second_index(dx);
				const double r2				   = support::constants::R2[idx2];
				const DoubleDouble one_plus_dx = types::exact_add(1.0, dx);
				const DoubleDouble r2_prod	   = quick_mult(r2, one_plus_dx);
				const double dx2_hi			   = r2_prod.hi - 1.0; // Exact by Sterbenz, r2_prod.hi ~ 1
				const DoubleDouble dx2		   = types::exact_add(dx2_hi, r2_prod.lo);

				const DoubleDouble p = pow_kernel_detail::compensated_horner<4>(dx2, POW_DD_LOG2P_COEFFS);

				// log2(1 + dx2) ~ dx2 * P(dx2)
				const DoubleDouble log2_1p = quick_mult(dx2, p);

				const auto & lr				  = LOG2_R_TD[idx_x];
				const DoubleDouble log2_x_low = pow_kernel_detail::log2_correction(lr, idx2, log2_1p);

				// Keep the low bits of e_x + lr.hi before multiplying by y6.
				const DoubleDouble hi_dd  = types::exact_add(e_x, lr.hi);
				const DoubleDouble log2_x = pow_kernel_detail::ordered_add(hi_dd, log2_x_low);

				// 2^6 * y * log2(x). In the gated range |y6_log2_x.hi| < 512 * 2^6.
				DoubleDouble y6_log2_x = quick_mult(y6, log2_x);

				// Shift the exponent by 512 to keep reconstruction in range near overflow and underflow.
				if (scale != 1.0)
				{
					y6_log2_x.hi += (scale > 1.0) ? -512.0 * 0x1.0p6 : 512.0 * 0x1.0p6;
				}

				const double hm		   = support::fp::nearest_integer(y6_log2_x.hi);
				const double lo6_hi	   = y6_log2_x.hi - hm; // Exact, |lo6_hi| <= 0.5
				const DoubleDouble lo6 = types::exact_add(lo6_hi, y6_log2_x.lo);

				const int hm_i		 = static_cast<int>(hm);
				const unsigned idx_y = static_cast<unsigned>(hm_i) & 0x3f;

				const cpp::int64_t exp2_hi_i =
					static_cast<cpp::int64_t>(static_cast<cpp::uint64_t>(static_cast<cpp::int64_t>(hm_i >> 6)) << FPBits_t::fraction_length);
				const cpp::int64_t exp2_mid_hi_i =
					static_cast<cpp::int64_t>(FPBits_t(support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)].hi).uintval());
				const cpp::int64_t exp2_mid_lo_i =
					static_cast<cpp::int64_t>(FPBits_t(support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)].mid).uintval());

				const cpp::uint64_t exp2_hm_hi_i = static_cast<cpp::uint64_t>(exp2_hi_i + exp2_mid_hi_i) + sign;
				const cpp::uint64_t exp2_hm_lo_i = idx_y != 0 ? static_cast<cpp::uint64_t>(exp2_hi_i + exp2_mid_lo_i) + sign : sign;

				const DoubleDouble exp2_hm{FPBits_t(exp2_hm_hi_i).get_val(), FPBits_t(exp2_hm_lo_i).get_val()};

				const DoubleDouble pp = pow_kernel_detail::compensated_horner<6>(lo6, POW_DD_EXP2_COEFFS);
				const DoubleDouble rr = quick_mult(exp2_hm, pp);

				const double error = FPBits_t(rr.hi).abs().get_val() * 0x1p-74;
				if (pow_kernel_detail::round_pair({rr.hi, rr.lo - error}) != pow_kernel_detail::round_pair({rr.hi, rr.lo + error}) ||
					(scale < 1.0 && FPBits_t(rr.hi).abs().get_val() <= 0x1p-510 && FPBits_t(rr.lo).abs().get_val() <= error))
				{
					return pow_wide(m_x, static_cast<int>(e_x), y6 * 0x1p-6, hm_i / 64 + FPBits_t(scale).get_exponent(), sign, final_rounding);
				}

				const double collapsed = pow_kernel_detail::round_pair(rr);
				if (scale > 1.0 && FPBits_t(collapsed).abs().get_val() >= 0x1p512)
				{
					return support::fp::overflow_result<double>(FPBits_t(collapsed).sign());
				}

				const double result = collapsed * scale;

				// A subnormal result can round twice if the pair collapses before scaling.
				if (scale < 1.0)
				{
					if (FPBits_t(result).abs().uintval() <= FPBits_t::min_normal().uintval())
					{
						// A final subnormal unit of 2^-1074 corresponds to 2^-562 before scaling by 2^-512.
						const bool neg				= rr.hi < 0.0;
						const double scale_to_units = neg ? -0x1.0p562 : 0x1.0p562;
						return pow_int_detail::round_subnormal_units(rr.hi * scale_to_units, rr.lo * scale_to_units, neg, support::fenv::get_rounding_mode());
					}
				}

				return result;
			}

			template <typename T>
			[[nodiscard]] constexpr bool pow_grid_eligible(support::fp::FPBits<T> base, support::fp::FPBits<T> exponent) noexcept
			{
				using Bits	 = support::fp::FPBits<T>;
				const auto x = base.uintval();
				const auto y = exponent.uintval() & ~Bits::sign_mask;

				// For |y| < 8, a set bit below the top 13 fraction bits forces a denominator of at least 4096.
				constexpr auto low_bits = Bits::fraction_mask >> 13;

				// Keep |y log2(x)| below 64. Only x = 1 can yield a dyadic result here.
				return x - Bits(T{0x1p-8}).uintval() < Bits(T{0x1p8}).uintval() - Bits(T{0x1p-8}).uintval() && x != Bits(T{1}).uintval() &&
					   y - Bits(T{0x1p-20}).uintval() < Bits(T{8}).uintval() - Bits(T{0x1p-20}).uintval() && (y & low_bits) != 0;
			}

			// The bound allows both fused and separate roundings so MSVC can skip the intrinsics here.
			template <bool Bounded = false>
			[[nodiscard]] constexpr double pow_madd(double x, double y, double z) noexcept
			{
				return Bounded || (support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST)
						   ? (x * y) + z
						   : support::multiply_add(x, y, z);
			}

			// Choose the rounding path once for both Horner steps.
			[[nodiscard]] constexpr double pow_quadratic(double x, double c0, double c1, double c2) noexcept
			{
				return support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST ? x * (x * c2 + c1) + c0
																													   : support::polyeval(x, c0, c1, c2);
			}

			template <cpp::size_t First = 0, bool Bounded = false>
			[[nodiscard]] constexpr double pow_quintic(double x, double x2, const double (&coeffs)[First + 6]) noexcept
			{
				const double c0 = pow_madd<Bounded>(x, coeffs[First + 1], coeffs[First]);
				const double c1 = pow_madd<Bounded>(x, coeffs[First + 3], coeffs[First + 2]);
				const double c2 = pow_madd<Bounded>(x, coeffs[First + 5], coeffs[First + 4]);
				if constexpr (Bounded)
				{
					return c0 + x2 * (c1 + x2 * c2);
				}
				else
				{
					return pow_quadratic(x2, c0, c1, c2);
				}
			}

			// LLVM libc uses the same test. https://github.com/llvm/llvm-project/blob/4357c461a92e2dbd2eb73bd70421d5c983166dfd/libc/src/__support/math/pow.h
			CCM_ALWAYS_INLINE constexpr double pow_fast_reconstruct(const DoubleDouble & y6_log2_x, double eps, cpp::uint64_t sign, bool & accepted) noexcept
			{
				// Inlining lets the caller branch directly on the interval test.
				using FPBits_t = support::fp::FPBits<double>;

				const double hm		= support::fp::nearest_integer(y6_log2_x.hi);
				const double lo6_hi = y6_log2_x.hi - hm; // Exact subtraction with |lo6_hi| <= 0.5
				const double z		= lo6_hi + y6_log2_x.lo;
				const double z_lo	= (lo6_hi - z) + y6_log2_x.lo;

				// Mask the unpredictable sign before testing for polynomial underflow at tiny nonzero z.
				if (const double z_abs = FPBits_t::abs_value(z); CCM_UNLIKELY(z_abs < 0x1.0p-200 && z_abs != 0.0))
				{
					accepted = false;
					return 0.0;
				}

				const int hm_i = static_cast<int>(hm);

				// Tang's table reduction uses the low six bits of hm: https://doi.org/10.1145/63522.214389
				const unsigned idx_y = static_cast<unsigned>(hm_i) & 0x3f;

				// Apply the sign before rounding because rounding upward or downward depends on it.
				const auto & exp2_mid	 = support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)];
				const double e_hi		 = support::bit_cast<double>(support::bit_cast<cpp::uint64_t>(exp2_mid.hi) ^ sign);
				const double e_lo		 = support::bit_cast<double>(support::bit_cast<cpp::uint64_t>(exp2_mid.mid) ^ sign);
				const auto exp2_biased	 = static_cast<cpp::uint64_t>(static_cast<cpp::int64_t>(hm_i >> 6) + FPBits_t::exponent_bias);
				const double exp2_hi_val = support::bit_cast<double>(exp2_biased << FPBits_t::fraction_length);

				DoubleDouble w = types::exact_mult(POW_FAST_EXP2_C1.hi, z);
				w.lo		   = pow_madd(POW_FAST_EXP2_C1.hi, z_lo, pow_madd(POW_FAST_EXP2_C1.lo, z, w.lo));

				const double z2 = z * z;
				const double a	= pow_madd(z, POW_FAST_EXP2_COEFFS[1], POW_FAST_EXP2_COEFFS[0]);
				const double b	= pow_madd(z, POW_FAST_EXP2_COEFFS[3], POW_FAST_EXP2_COEFFS[2]);
				const double c	= pow_madd(z2, POW_FAST_EXP2_COEFFS[4], b);
				const double pv = pow_madd(z2, c, a);
				const double s	= pow_madd(z2, pv, w.lo);

				// (e_hi + e_lo) * (1 + w.hi + s)
				const DoubleDouble prod = types::exact_mult(e_hi, w.hi);

				// Fast2Sum requires |e_hi| >= |prod.hi| (Dekker: https://doi.org/10.1007/BF01397083).
				const DoubleDouble sum = types::exact_add(e_hi, prod.hi);
				const double tail	   = pow_madd(e_hi, s, prod.lo) + pow_madd(e_lo, w.hi, e_lo);
				const double r_hi	   = sum.hi;
				const double r_lo	   = sum.lo + tail;

				// Allow for directed rounding of the Fast2Sum residual. See Theorem 3.1 in https://doi.org/10.1145/3054947
				const double err   = r_hi * eps;
				const double lower = r_hi + (r_lo - err);
				const double upper = r_hi + (r_lo + err);

				// Ziv's test accepts only if both ends round to the same double: https://doi.org/10.1145/114697.116813
				accepted = lower == upper;

				// The final power-of-two scale is exact because the result stays normal.
				return upper * exp2_hi_val;
			}

#ifdef CCMATH_COMPILER_MSVC
			CCM_NEVER_INLINE
#endif
			constexpr double pow_near_one(double u, double y6, cpp::uint64_t sign, bool & accepted) noexcept
			{
				const DoubleDouble scaled = types::exact_mult(y6, u);
				if (scaled.hi < -0x1.6p15 || scaled.hi > 0x1.6p15)
				{
					accepted = false;
					return 0.0;
				}

				const auto & c			= POW_DD_LOG2P_COEFFS;
				const double p			= pow_quadratic(u, c[1].hi, c[2].hi, pow_quadratic(u, c[3].hi, c[4].hi, c[5].hi));
				const double tail		= pow_madd(u, p, c[0].lo);
				const DoubleDouble head = types::exact_mult(scaled.hi, c[0].hi);
				const double low		= pow_madd(scaled.hi, tail, pow_madd(scaled.lo, c[0].hi, head.lo));

				const double second_order = support::fp::FPBits<double>::abs_value(scaled.hi * u);
				const double eps		  = pow_madd(second_order, 0x1p-54, 0x1p-63);
				return pow_fast_reconstruct(types::exact_add(head.hi, low), eps, sign, accepted);
			}

			[[nodiscard]] CCM_ATTR_CONST constexpr bool is_pow_near_one(double base, double exp) noexcept
			{
				using Bits			= support::fp::FPBits<double>;
				const auto exponent = support::bit_cast<cpp::uint64_t>(exp) & ~Bits::sign_mask;
				if (exponent >= Bits::exponent_mask || exponent < support::bit_cast<cpp::uint64_t>(POW_FAST_Y6_LIMIT * 0x1p-6))
				{
					return false;
				}

				const auto magnitude = support::bit_cast<cpp::uint64_t>(base) & ~Bits::sign_mask;
				return magnitude >= support::bit_cast<cpp::uint64_t>(1.0 - 0x1.1p-10) && magnitude <= support::bit_cast<cpp::uint64_t>(1.0 + 0x1.1p-10);
			}

			[[nodiscard]] constexpr bool pow_uses_runtime_fma() noexcept
			{
				return rt::use_fused_multiply_add && !support::is_constant_evaluated();
			}

			template <bool FastOnly = false>
			constexpr cpp::conditional_t<FastOnly, types::Optional<double>, double> pow_kernel(double base, double exp,
																							   cpp::uint64_t sign) noexcept // NOLINT(bugprone-exception-escape)
			{
				using FPBits_t = support::fp::FPBits<double>;

				const double y6 = exp * 0x1.0p6;
				if (is_pow_near_one(base, exp) && (pow_uses_runtime_fma() || support::fenv::rounding_mode_is_round_to_nearest()))
				{
					bool accepted	  = false;
					const double fast = pow_near_one(base - 1.0, y6, sign, accepted);
					if (accepted)
					{
						return fast;
					}
				}

				FPBits_t base_bits(base);
				int exponent_adjust = 0;

				if (CCM_UNLIKELY(base_bits.is_subnormal()))
				{
					base_bits		= FPBits_t(static_cast<double>(base_bits.get_mantissa()));
					exponent_adjust = -1074;
				}

				const int e_x				   = static_cast<int>(base_bits.get_biased_exponent()) - FPBits_t::exponent_bias + exponent_adjust;
				const cpp::uint64_t x_mantissa = base_bits.uintval() & FPBits_t::fraction_mask;
				const unsigned idx_x		   = static_cast<unsigned>(x_mantissa >> (FPBits_t::fraction_length - 7));
				const double m_x			   = support::bit_cast<double>(x_mantissa | support::bit_cast<cpp::uint64_t>(1.0));

				double dx = 0.0;

				// Powers of two have an exact integer logarithm, including normalized subnormals.
				DoubleDouble log2_x{static_cast<double>(e_x), 0.0};
				if (!support::is_constant_evaluated() || x_mantissa != 0)
				{
					const double r = support::constants::RD[static_cast<cpp::size_t>(idx_x)];
					if (pow_uses_runtime_fma())
					{
						dx = support::multiply_add(r, m_x, -1.0);
					}
					else
					{
						// The reciprocal is a multiple of 2^-8, so the residual in units of 2^-60 fits in 53 bits.
						const auto m		= static_cast<cpp::int64_t>(x_mantissa | (cpp::uint64_t{1} << FPBits_t::fraction_length));
						const auto residual = m * static_cast<cpp::int64_t>(r * 0x1p8) - (cpp::int64_t{1} << 60);
						dx					= static_cast<double>(residual) * 0x1p-60;
					}

					const DoubleDouble dx_c0 = types::exact_mult(POW_LOG2_COEFFS[0], dx);

					const double dx2 = dx * dx;
					const double p	 = pow_quintic<1>(dx, dx2, POW_LOG2_COEFFS);

					const auto & log2_r			= LOG2_R_TD[static_cast<cpp::size_t>(idx_x)];
					const double log2_x_hi_part = static_cast<double>(e_x) + log2_r.hi;
					DoubleDouble log2_x_hi		= types::exact_add(log2_x_hi_part, dx_c0.hi);
					const double log2_x_lo		= pow_madd(dx2, p, dx_c0.lo + log2_r.mid);

					log2_x = types::exact_add(log2_x_hi.hi, log2_x_lo);
					log2_x.lo += log2_x_hi.lo + log2_r.lo;
				}

				DoubleDouble y6_log2_x = types::exact_mult(y6, log2_x.hi);
				y6_log2_x.lo		   = pow_madd(y6, log2_x.lo, y6_log2_x.lo);

				double scale					 = 1.0;
				bool clamped					 = false;
				constexpr double upper_exp_bound = 512.0 * 0x1.0p6;

				if (y6_log2_x.hi <= -upper_exp_bound || y6_log2_x.hi >= upper_exp_bound)
				{
					if (y6_log2_x.hi > 0.0)
					{
						scale = 0x1.0p512;
						y6_log2_x.hi -= 512.0 * 64.0;
						if (y6_log2_x.hi > 513.0 * 64.0)
						{
							y6_log2_x.hi = 513.0 * 64.0;

							// Clamping the high word invalidates its original residual.
							y6_log2_x.lo = 0.0;
							clamped		 = true;
						}
					}
					else
					{
						scale = 0x1.0p-512;
						y6_log2_x.hi += 512.0 * 64.0;
						if (y6_log2_x.hi < (-1076.0 + 512.0) * 64.0)
						{
							y6_log2_x.hi = -564.0 * 64.0;

							y6_log2_x.lo = 0.0;
							clamped		 = true;
						}
					}
				}

				// Recheck subnormal midpoints and possible overflow before accepting a scaled result.
				if (!clamped)
				{
					const auto y6_abs = FPBits_t::abs_value(y6);
					const double eps  = pow_madd(y6_abs, POW_FAST_ERR_PER_Y6, POW_FAST_ERR_BASE);

					double dd = 0.0;

					// Dekker splitting requires round to nearest when runtime FMA is unavailable.
					if (y6_abs < POW_FAST_Y6_LIMIT && (pow_uses_runtime_fma() || support::fenv::rounding_mode_is_round_to_nearest()))
					{
						bool accepted	  = false;
						const double fast = pow_fast_reconstruct(y6_log2_x, eps, sign, accepted);
						if (CCM_LIKELY(accepted))
						{
							if (scale == 1.0)
							{
								return fast;
							}

							if (scale < 1.0)
							{
								const double scaled = fast * scale;
								if (FPBits_t(fast - scaled * 0x1p512).abs().get_val() != 0x1p-563)
								{
									dd = scaled;
								}
							}
							else if (FPBits_t(fast).abs().get_val() < 0x1p512)
							{
								dd = fast * scale;
							}
						}
					}

					// Retry ambiguous powers with the specialized routines before spending constexpr steps on pow_wide.
					if constexpr (FastOnly)
					{
						if (dd == 0.0)
						{
							return {};
						}
					}

					const FPBits_t y(exp);
					const auto mant = y.get_explicit_mantissa();
					const int zeros = support::countr_zero(mant);
					const int k		= static_cast<int>(FPBits_t::fraction_length) - y.get_explicit_exponent() - zeros;
					const auto n	= mant >> zeros;
					if (k <= 31 && sign == 0 && pow_int_detail::round_near_power_of_two(base_bits.get_explicit_mantissa(), e_x, exp, n, k, dd))
					{
						support::fenv::raise_except_if_required(CCM_FE_INEXACT);
						return dd;
					}

					const bool small_fraction = k >= 2 && k <= 5 && n <= 63;
					if (small_fraction && scale != 1.0 && dd == 0.0 && FPBits_t(y6_log2_x.hi).abs().get_val() < 500.0 * 64.0)
					{
						// An exponent within 500 of the chosen scale (+512 or -512) keeps the seed normal.
						bool accepted = false;
						dd			  = pow_fast_reconstruct(y6_log2_x, eps, sign, accepted) * scale;
					}

					// Hubrecht et al. use this fallback in https://doi.org/10.1109/ARITH58626.2023.00028. Proofs at https://inria.hal.science/hal-04159652
					if (dd == 0.0)
					{
						if (support::is_constant_evaluated() && FPBits_t(y6_log2_x.hi).abs().get_val() < 0x1p-26)
						{
							dd = pow_wide(m_x, e_x, exp, FPBits_t(scale).get_exponent(), sign, !small_fraction);
						}
						else
						{
							dd = pow_double_double(idx_x, dx, m_x, static_cast<double>(e_x), y6, sign, scale, !small_fraction);
						}
					}

					if (small_fraction)
					{
						const int num	  = y.is_neg() ? -static_cast<int>(n) : static_cast<int>(n);
						const auto x_mant = base_bits.get_explicit_mantissa();
						dd				  = n <= 15 && k <= 4 ? pow_int_detail::round_small_dyadic<15, 16>(x_mant, e_x, num, 1 << k, dd)
															  : pow_int_detail::round_small_dyadic<63, 32>(x_mant, e_x, num, 1 << k, dd);
					}

					if (scale != 1.0)
					{
						const FPBits_t dd_bits(dd);
						if (dd_bits.is_inf())
						{
							support::fenv::report_error(ERANGE, CCM_FE_OVERFLOW);
						}
						else if (dd_bits.is_zero() || dd_bits.abs().uintval() < FPBits_t::min_normal().uintval())
						{
							support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW);
						}
					}

					return dd;
				}

				// The clamped exponent is beyond the overflow threshold or below half the least subnormal.
				if (support::is_constant_evaluated())
				{
					return pow_kernel_detail::constexpr_range_result<double>(scale > 1.0, sign != 0 ? types::Sign::NEG : types::Sign::POS);
				}

				const double hm		= support::fp::nearest_integer(y6_log2_x.hi);
				const double lo6_hi = y6_log2_x.hi - hm;
				const double lo6	= lo6_hi + y6_log2_x.lo;

				const int hm_i		 = static_cast<int>(hm);
				const unsigned idx_y = static_cast<unsigned>(hm_i) & 0x3f;

				const cpp::int64_t exp2_hi_i =
					static_cast<cpp::int64_t>(static_cast<cpp::uint64_t>(static_cast<cpp::int64_t>(hm_i >> 6)) << FPBits_t::fraction_length);
				const cpp::int64_t exp2_mid_hi_i =
					static_cast<cpp::int64_t>(FPBits_t(support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)].hi).uintval());
				const cpp::int64_t exp2_mid_lo_i =
					static_cast<cpp::int64_t>(FPBits_t(support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)].mid).uintval());

				const cpp::uint64_t exp2_hm_hi_i = static_cast<cpp::uint64_t>(exp2_hi_i + exp2_mid_hi_i) + sign;
				const cpp::uint64_t exp2_hm_lo_i = idx_y != 0 ? static_cast<cpp::uint64_t>(exp2_hi_i + exp2_mid_lo_i) + sign : sign;

				const double exp2_hm_hi = FPBits_t(exp2_hm_hi_i).get_val();
				const double exp2_hm_lo = FPBits_t(exp2_hm_lo_i).get_val();

				const double lo6_sqr = lo6 * lo6;
				const double d0		 = support::multiply_add(lo6, POW_EXP2_COEFFS[2], POW_EXP2_COEFFS[1]);
				const double d1		 = support::multiply_add(lo6, POW_EXP2_COEFFS[4], POW_EXP2_COEFFS[3]);
				const double pp		 = support::polyeval(lo6_sqr, d0, d1, POW_EXP2_COEFFS[5]);

				double result = support::multiply_add(exp2_hm_hi * lo6, pp, exp2_hm_lo);
				result += exp2_hm_hi;

				support::fenv::set_errno_if_required(ERANGE);
				return result * scale;
			}

			constexpr double pow_impl(double base, double exp) noexcept
			{
				using FPBits_t = support::fp::FPBits<double>;
				using Sign	   = types::Sign;

				if (!support::is_constant_evaluated())
				{
					base = support::fp::rounding_barrier(base);
				}

				FPBits_t const base_bits(base);
				FPBits_t const exp_bits(exp);

				const auto base_abs				 = base_bits.uintval() & ~FPBits_t::sign_mask;
				const auto exp_abs				 = exp_bits.uintval() & ~FPBits_t::sign_mask;
				constexpr cpp::uint64_t one_bits = FPBits_t::one().uintval();
				const bool has_nan				 = base_abs > FPBits_t::exponent_mask || exp_abs > FPBits_t::exponent_mask;

				const auto returns_one = [&]()
				{
					return exp_abs == 0 || base_bits.uintval() == one_bits;
				};

				if (CCM_UNLIKELY(has_nan || returns_one()))
				{
					// A signaling NaN raises invalid even when the result is one.
					if (base_bits.is_signaling_nan() || exp_bits.is_signaling_nan())
					{
						support::fenv::raise_except_if_required(CCM_FE_INVALID);
					}

					return returns_one() ? 1.0 : support::fp::deterministic_result(cpp::numeric_limits<double>::quiet_NaN(), base, exp);
				}

				if (base_abs == 0)
				{
					const bool out_is_neg = base_bits.sign().is_neg() && is_odd_integer(exp);

					if (exp_bits.is_neg())
					{
						return pow_kernel_detail::negative_power_of_zero(exp_bits, out_is_neg);
					}

					return out_is_neg ? -0.0 : 0.0;
				}

				if (base_abs == FPBits_t::exponent_mask)
				{
					// pow(-inf, y) has a negative result only for odd integer y.
					const bool out_is_neg = base_bits.sign().is_neg() && is_odd_integer(exp);
					if (exp_bits.is_neg())
					{
						return out_is_neg ? -0.0 : 0.0;
					}

					return FPBits_t::inf(out_is_neg ? Sign::NEG : Sign::POS).get_val();
				}

				if (exp_abs == FPBits_t::exponent_mask)
				{
					if (base_abs == one_bits)
					{
						return 1.0;
					}

					if (exp_bits.sign().is_neg())
					{
						return base_abs < one_bits ? cpp::numeric_limits<double>::infinity() : 0.0;
					}

					return base_abs < one_bits ? 0.0 : cpp::numeric_limits<double>::infinity();
				}

				if (base < 0.0 && !is_integer(exp))
				{
					support::fenv::report_error(EDOM, CCM_FE_INVALID);
					return cpp::numeric_limits<double>::quiet_NaN();
				}

				cpp::uint64_t sign = 0;
				if (base < 0.0)
				{
					if (is_odd_integer(exp))
					{
						sign = FPBits_t::sign_mask;
					}

					base = base_bits.abs().get_val();
				}

				// |log2(base)| <= 1074. For |exp| <= 2^-66 the result stays strictly between the two midpoints around one.
				if (exp_abs <= support::bit_cast<cpp::uint64_t>(0x1p-66))
				{
					const bool above = (base > 1.0) != exp_bits.is_neg();
					support::fenv::raise_except_if_required(CCM_FE_INEXACT);
					switch (support::fenv::get_rounding_mode())
					{
					case CCM_FE_UPWARD	  : return FPBits_t(one_bits + static_cast<unsigned>(above)).get_val();
					case CCM_FE_DOWNWARD  : [[fallthrough]];
					case CCM_FE_TOWARDZERO: return FPBits_t(one_bits - static_cast<unsigned>(!above)).get_val();
					default				  : return 1.0;
					}
				}

				const int fraction_bits = pow_kernel_detail::fraction_bits(exp_bits);
				if (fraction_bits > 10)
				{
					return pow_kernel(base, exp, sign);
				}

				if (exp == 1.0)
				{
					return base_bits.get_val();
				}

				if (exp == -1.0)
				{
					// There is no binary64 base between 2^-1024 and the reciprocal of max finite.
					if (base_abs <= support::bit_cast<cpp::uint64_t>(0x1p-1024))
					{
						support::fenv::report_error(ERANGE, CCM_FE_OVERFLOW | CCM_FE_INEXACT);
						const auto s = base_bits.sign();
						switch (support::fenv::get_rounding_mode())
						{
						case CCM_FE_TOWARDZERO: return FPBits_t::max_normal(s).get_val();
						case CCM_FE_UPWARD	  : return s.is_neg() ? FPBits_t::max_normal(s).get_val() : FPBits_t::inf(s).get_val();
						case CCM_FE_DOWNWARD  : return s.is_pos() ? FPBits_t::max_normal(s).get_val() : FPBits_t::inf(s).get_val();
						default				  : return FPBits_t::inf(s).get_val();
						}
					}

					// Dividing the original signed operand avoids a second rounding at the subnormal boundary.
					double r = 1.0 / base_bits.get_val();
					if (pow_kernel_detail::uses_directed_constexpr_rounding())
					{
						int mode = support::fenv::get_rounding_mode();
						if (base_bits.is_neg() && (mode == CCM_FE_UPWARD || mode == CCM_FE_DOWNWARD))
						{
							mode = mode == CCM_FE_UPWARD ? CCM_FE_DOWNWARD : CCM_FE_UPWARD;
						}

						const double mag =
							pow_int_detail::round_small_dyadic<1, 1>(base_bits.get_explicit_mantissa(), base_bits.get_explicit_exponent(), -1, 1, r, mode);
						r = base_bits.is_neg() ? -mag : mag;
					}

					if (FPBits_t(r).is_subnormal() && base_bits.get_mantissa() != 0)
					{
						support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
					}

					return r;
				}

				if (exp == 2.0 && base < 0x1p512)
				{
					// Multiply on the subnormal grid rather than scaling a rounded normal product.
					double r = base * base;
					if (pow_kernel_detail::uses_directed_constexpr_rounding())
					{
						r = pow_int_detail::round_small_dyadic<2, 1>(base_bits.get_explicit_mantissa(), base_bits.get_explicit_exponent(), 2, 1, r);
					}

					if (base >= 0x1p-511)
					{
						return r;
					}

					const auto m = base_bits.get_explicit_mantissa();
					const int e	 = base_bits.get_explicit_exponent() - static_cast<int>(FPBits_t::fraction_length) + support::countr_zero(m);
					if (e < -537 && FPBits_t(r).uintval() < FPBits_t::min_normal().uintval())
					{
						support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
					}

					return r;
				}

				if (exp == -2.0 && base >= 0x1p511)
				{
					// Scaling the rounded reciprocal square can lose the side of a subnormal rounding boundary.
					const int e		  = base_bits.get_exponent();
					const auto m	  = base_bits.get_explicit_mantissa();
					const double norm = FPBits_t(one_bits | base_bits.get_mantissa()).get_val();
					const double seed = _internal::impl::ldexp_impl(1.0 / (norm * norm), -2 * e);
					const double r	  = pow_int_detail::round_small_dyadic<2, 1>(m, e, -2, 1, seed);
					if (FPBits_t(r).uintval() < FPBits_t::min_normal().uintval() && (base_bits.get_mantissa() != 0 || e > 537))
					{
						support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW | CCM_FE_INEXACT);
					}

					return r;
				}

				// For y >= 3/2, a 54-bit midpoint allows at most 36 odd-part bits in the base.
				if (fraction_bits >= 2 || CCM_UNLIKELY((base_bits.uintval() & 0x1ffffU) == 0))
				{
					const int k			   = fraction_bits > 0 ? fraction_bits : 0;
					const double numerator = support::bit_cast<double>(exp_abs) * static_cast<double>(1 << k);
					if (numerator <= 1075.0)
					{
						if (const auto exact = pow_int_detail::exact_dyadic_power(base_bits, exp_bits.is_neg(), static_cast<unsigned>(numerator), k, sign))
						{
							return *exact;
						}
					}
				}

				// At |exp| <= 128 the relative error allowance stays below 2^-55, limiting retries.
				if (support::is_constant_evaluated() && support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST && fraction_bits <= 1 && exp != 0.5 &&
					exp >= -128.0 && exp <= 128.0)
				{
					if (const auto fast = pow_kernel<true>(base, exp, sign))
					{
						return *fast;
					}
				}

				if (fraction_bits <= 0 && exp_abs <= support::bit_cast<cpp::uint64_t>(1024.0))
				{
					const auto exp_i		= static_cast<cpp::int64_t>(exp);
					const cpp::uint64_t mag = exp_i < 0 ? static_cast<cpp::uint64_t>(-(exp_i + 1)) + 1U : static_cast<cpp::uint64_t>(exp_i);
					if (FPBits_t(base).is_normal())
					{
						// Apply the sign before rounding. Negating an upward-rounded magnitude rounds a negative result downward.
						const auto signed_power = [sign](DoubleDouble p) constexpr noexcept
						{
							return sign == 0 ? p : DoubleDouble{-p.hi, -p.lo};
						};

						// With |log2(base)| <= 8, powers through 64 stay within [2^-512, 2^512] and leave room for the residual.
						if (!support::is_constant_evaluated() && mag <= 64 && base >= 0x1p-8 && base <= 0x1p8)
						{
							const auto p = signed_power(pow_int_detail::ipow(base, mag));
							return exp_i < 0 ? pow_int_detail::reciprocal(p) : p.hi + p.lo;
						}

						auto sp		= pow_int_detail::ipow_scaled(base, mag);
						sp.mantissa = signed_power(sp.mantissa);
						if (exp_i < 0)
						{
							const double r = pow_int_detail::reconstruct_scaled(sp, pow_int_detail::reciprocal(sp.mantissa));
							if (const FPBits_t r_bits(r); r_bits.is_finite() && !r_bits.is_zero() && !r_bits.is_subnormal())
							{
								return r;
							}
						}
						else
						{
							const double r = pow_int_detail::reconstruct_scaled(sp.mantissa, sp.exp2, support::fenv::get_rounding_mode());
							if (const FPBits_t r_bits(r); r_bits.is_finite() && !r_bits.is_zero())
							{
								if (r_bits.is_subnormal())
								{
									support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW);
								}

								return r;
							}
						}
					}
				}

				// x^(k + 1/2) = sqrt(x)^(2k + 1). Check the exponent range before doubling to keep the product finite.
				if (fraction_bits == 1 && exp_abs <= support::bit_cast<cpp::uint64_t>(1024.0))
				{
					const double two_exp = exp * 2.0;

					if (exp == 0.5)
					{
						return pow_int_detail::positive_sqrt(base);
					}

					if (exp == -0.5)
					{
						return pow_int_detail::cr_rsqrt(base, support::fenv::get_rounding_mode());
					}

					const auto m					   = static_cast<cpp::int64_t>(two_exp);
					const cpp::uint64_t mag			   = m < 0 ? static_cast<cpp::uint64_t>(-(m + 1)) + 1U : static_cast<cpp::uint64_t>(m);
					const pow_int_detail::ScaledPow sp = pow_int_detail::ipow_scaled(pow_int_detail::dd_sqrt(base), mag);
					if (m < 0)
					{
						const double r = pow_int_detail::reconstruct_scaled(sp, pow_int_detail::reciprocal(sp.mantissa));
						if (const FPBits_t r_bits(r); r_bits.is_finite() && !r_bits.is_zero() && !r_bits.is_subnormal())
						{
							return r;
						}
					}
					else
					{
						const double r = pow_int_detail::reconstruct_scaled(sp.mantissa, sp.exp2, support::fenv::get_rounding_mode());
						if (const FPBits_t r_bits(r); r_bits.is_finite() && !r_bits.is_zero())
						{
							if (r_bits.is_subnormal())
							{
								support::fenv::report_error(ERANGE, CCM_FE_UNDERFLOW);
							}

							return r;
						}
					}
				}

				if (base == 1.0)
				{
					return FPBits_t(sign | one_bits).get_val();
				}

				// Even the nearest binary64 neighbors of one give |y log2(x)| > 1075 here. Every such y is an even integer.
				if (exp_bits.abs().get_val() >= 0x1.74910d52d3053p62)
				{
					const bool overflow = (base > 1.0) != exp_bits.is_neg();
					support::fenv::report_error(ERANGE, (overflow ? CCM_FE_OVERFLOW : CCM_FE_UNDERFLOW) | CCM_FE_INEXACT);
					if (!overflow)
					{
						return support::fenv::get_rounding_mode() == CCM_FE_UPWARD ? FPBits_t::min_subnormal().get_val() : 0.0;
					}

					switch (support::fenv::get_rounding_mode())
					{
					case CCM_FE_DOWNWARD  : [[fallthrough]];
					case CCM_FE_TOWARDZERO: return FPBits_t::max_normal().get_val();
					default				  : return FPBits_t::inf().get_val();
					}
				}

				return pow_kernel(base, exp, sign);
			}
		} // namespace internal::impl

		constexpr double pow_impl(double base, double exp) noexcept
		{
			return internal::impl::pow_impl(base, exp);
		}
	} // namespace gen::impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
