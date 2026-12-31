/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code was borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/math/accel/scalar.hpp"
#include "../../../__internal/math/expo/exp2_float_impl.hpp"
#include "../../../__internal/predef/attributes/const.hpp"
#include "../../../__internal/predef/likely.hpp"
#include "../../../__internal/predef/unlikely.hpp" // IWYU pragma: keep
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/common_math_constants.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/host_fenv.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/nearest_integer.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/helpers/exp10.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/support/multiply_add.hpp"
#include "../../../__internal/support/poly_eval.hpp"
#include "../../../__internal/types/double_double.hpp"
#include "../../../__internal/types/dyadic_float.hpp"
#include "../../../__internal/types/optional.hpp"
#include "../../../__internal/types/sign.hpp"
#include "../../../__internal/types/triple_double.hpp"
#include "../__sqrt/kernel.hpp"
#include "../__sqrt/policy.hpp"
#include "pow_impl.hpp"
#include "powf_data.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen::impl
	{
		namespace internal::impl
		{
			using namespace _internal::types;

			inline constexpr cpp::uint64_t error_tolerance = rt::use_fused_multiply_add ? 64 : 128;

			constexpr double powf_double_double(int idx_x, double dx, double y6, double lo6_hi, const DoubleDouble & exp2_hi_mid)
			{
				using DoubleBits = support::fp::FPBits<double>;

				const auto idx2	 = pow_kernel_detail::second_index(dx);
				const double dx2 = support::multiply_add(1.0 + dx, support::constants::R2[idx2], -1.0); // Exact
				const auto p	 = support::polyeval(DoubleDouble{dx2, 0.0}, POW_DD_LOG2P_COEFFS);

				// log2(1 + dx2) ~ dx2 * P(dx2)
				const auto & lr	  = LOG2_R_TD[static_cast<cpp::size_t>(idx_x)];
				const auto log2_x = pow_kernel_detail::log2_correction(lr, idx2, quick_mult(dx2, p));

				// 2^6 * (y * log2(x) - (hi + mid)) = 2^6 * lo
				const auto lo6		  = pow_kernel_detail::ordered_add(quick_mult(y6, log2_x), {lo6_hi, 0.0});
				const auto pp		  = support::polyeval(lo6, POW_DD_EXP2_COEFFS);
				const DoubleDouble rr = quick_mult(exp2_hi_mid, pp);

				// Make sure the sum is normalized:
				const DoubleDouble r = exact_add(rr.hi, rr.lo);

				// Round to odd.
				cpp::uint64_t r_bits = support::bit_cast<cpp::uint64_t>(r.hi);
				if (CCM_UNLIKELY(((r_bits & 0xfff'ffff) == 0) && (r.lo != 0.0)))
				{
					const types::Sign hi_sign = DoubleBits(r.hi).sign();
					if (const types::Sign lo_sign = DoubleBits(r.lo).sign(); hi_sign == lo_sign)
					{
						++r_bits;
					}
					else
					{
						--r_bits;
					}
				}

				return support::bit_cast<double>(r_bits);
			}

			template <bool Signal = true>
			[[nodiscard]] constexpr float narrow_powf(double value) noexcept
			{
				const double magnitude = value < 0.0 ? -value : value;
#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
				// A native cast also rounds subnormals when no range error needs to be signaled.
				if (support::is_constant_evaluated() && support::fenv::configured_rounding_mode == CCM_FE_TONEAREST)
				{
					if (magnitude <= 0x1.fffffep127)
					{
						return static_cast<float>(value);
					}

					if (magnitude >= 0x1p128)
					{
						return support::fp::FPBits<float>::inf(value < 0.0 ? types::Sign::NEG : types::Sign::POS).get_val();
					}
				}
#endif

				if (CCM_UNLIKELY(magnitude < 0x1p-126 || magnitude > 0x1.fffffep127) ||
					pow_kernel_detail::uses_directed_constexpr_rounding()) // Binary32 normal range.
				{
					return DyadicFloat<64>(value).generic_as<float, Signal>();
				}

				return static_cast<float>(value);
			}

			constexpr types::Optional<float> handle_exceptional_cases(float & x, float & y, support::fp::FPBits<float> & xbits,
																	  support::fp::FPBits<float> & ybits, const cpp::uint32_t & x_u, int & exponent,
																	  cpp::uint64_t & sign)
			{
				using FloatBits = support::fp::FPBits<float>;

				const cpp::uint32_t x_abs = x_u & ~FloatBits::sign_mask;
				const cpp::uint32_t y_u	  = ybits.uintval();
				const cpp::uint32_t y_abs = y_u & ~FloatBits::sign_mask;

				if (CCM_UNLIKELY(xbits.is_nan() || ybits.is_nan()))
				{
					const float nan = support::fp::nan_from_inputs(x, y);
					return y_abs == 0 || x_u == 0x3f80'0000 ? 1.0F : nan;
				}

				constexpr cpp::uint32_t large_y = 0x4f17'0000U; // 151 * 2^24.
				if (CCM_UNLIKELY((y_abs & 0x0007'ffff) == 0 || y_abs > large_y))
				{
					if (y_abs == 0)
					{
						return 1.0F;
					}

					switch (y_abs) // NOLINT(hicpp-multiway-paths-covered)
					{
					case 0x7f800000:
					{ // y is +/-infinity
						if (x_abs == 0x3f80'0000)
						{
							return 1.0F; // pow(+/-1, +/-inf) = 1.0F
						}

						if (x == 0.0F && y_u == 0xff80'0000)
						{
							// pow(+/-0, -inf) returns +inf without raising FE_DIVBYZERO.
							return pow_kernel_detail::negative_power_of_zero(ybits, false);
						}

						return ((x_abs < 0x3f80'0000) == (y_u == 0xff80'0000)) ? FloatBits::inf().get_val() : 0.0F;
					}
					default:
						switch (y_u)
						{
						case 0x3f00'0000: // y = 0.5f
						{
							if (CCM_UNLIKELY(x == 0.0F || x_u == 0xff80'0000))
							{
								return x * x;
							}

							if (x < 0.0F)
							{
								support::fenv::report_error(EDOM, CCM_FE_INVALID);
								return FloatBits::quiet_nan().get_val();
							}

							if (!support::is_constant_evaluated() && rt::has_native_sqrt<float>)
							{
								return rt::sqrt_rt(x);
							}

							const float root = _internal::gen::sqrt_gen<float>(x);
							if (static_cast<double>(root) * root != x)
							{
								support::fenv::raise_except_if_required(CCM_FE_INEXACT);
							}

							return root;
						}
						case 0x3f80'0000: // y = 1.0f
							return x;
						case 0x4000'0000: // y = 2.0f
							return xbits.is_inf() ? FloatBits::inf().get_val() : narrow_powf(static_cast<double>(x) * x);
						default:
							if (is_integer(y) && y_u > 0x4000'0000 && y_u <= 0x41c0'0000 && x_abs != 0 && xbits.is_finite())
							{
								cpp::int_fast32_t msb			   = support::countl_zero(x_abs);
								msb								   = (msb > FloatBits::exponent_length) ? msb : FloatBits::exponent_length;
								cpp::int_fast32_t lsb			   = support::countr_zero(x_abs);
								lsb								   = (lsb > FloatBits::fraction_length) ? FloatBits::fraction_length : lsb;
								const cpp::int_fast32_t extra_bits = FloatBits::total_length - 2 - lsb - msb;

								if (const auto iter = static_cast<cpp::int_fast32_t>(y); extra_bits * iter <= FloatBits::fraction_length + 2)
								{
									const auto x_d = static_cast<double>(x);
									double result  = x_d;

									// Scanning from the high bit keeps magnitudes monotone for the range checks.
									for (int bit = 1 << (support::bit_width(static_cast<cpp::uint32_t>(iter)) - 2); bit != 0; bit >>= 1)
									{
										result *= result;
										if ((iter & bit) != 0)
										{
											result *= x_d;
										}

										const double magnitude = result < 0.0 ? -result : result;

										// 2^128 exceeds binary32 range, and 2^-150 is halfway to the least subnormal.
										if (magnitude >= 0x1p128 || magnitude <= 0x1p-150)
										{
											const auto s = xbits.is_neg() && (iter & 1) != 0 ? types::Sign::NEG : types::Sign::POS;
											return magnitude >= 0x1p128 ? support::fp::overflow_result<float>(s) : support::fp::underflow_result<float>(s);
										}
									}

									return narrow_powf(result);
								}
							}

							// Even (1 - 2^-24)^(151 * 2^24) falls below 2^-150.
							if (y_abs > large_y)
							{
								y = support::bit_cast<float>((y_u & FloatBits::sign_mask) + 0x4f80'0000U); // Clamp to signed 2^32.
							}
						}
					}
				}

				if (CCM_UNLIKELY(((x_u & 0x801f'ffffU) == 0) || x_u >= 0x7f80'0000U || x_u < 0x0080'0000U))
				{
					switch (x_u)
					{
					case 0x3f80'0000: // x = 1.0f
						return 1.0F;
					case 0x4000'0000: // x = 2.0f
						if (!pow_kernel_detail::uses_directed_constexpr_rounding() && (y >= -126.0F || is_integer(y)))
						{
							return _internal::impl::exp2_float_impl(y);
						}

						break;
					case 0x4120'0000: // x = 10.0f
						if (!pow_kernel_detail::uses_directed_constexpr_rounding() && y >= -37.0F && y <= 38.0F)
						{
							return support::helpers::exp10_float(y);
						}

						break;
					default: break;
					}

					const bool x_is_neg = x_u >= FloatBits::sign_mask;

					if (x == 0.0F)
					{
						const bool out_is_neg = x_is_neg && is_odd_integer(FloatBits(y_u).get_val());
						if (y_u > 0x8000'0000U) // pow(0, negative number) = inf
						{
							return pow_kernel_detail::negative_power_of_zero(ybits, out_is_neg);
						}

						return out_is_neg ? -0.0F : 0.0F; // pow(0, positive number) = 0
					}

					if (x_abs == 0x7f80'0000) // x is +/-inf
					{
						const bool out_is_neg = x_is_neg && is_odd_integer(FloatBits(y_u).get_val());
						if (y_u >= FloatBits::sign_mask)
						{
							return out_is_neg ? -0.0F : 0.0F;
						}

						return FloatBits::inf(out_is_neg ? types::Sign::NEG : types::Sign::POS).get_val();
					}

					// Normalize denormal inputs
					if (x_abs < 0x0080'0000U)
					{
						exponent -= 64;
						x *= 0x1.0p64F;
					}

					// A finite negative base requires an integer exponent here.
					if (x_is_neg)
					{
						if (is_integer(y))
						{
							x = -x;
							if (is_odd_integer(y))
							{
								sign = 0x8000'0000'0000'0000ULL;
							} // sign = -1.0
						}
						else
						{
							support::fenv::report_error(EDOM, CCM_FE_INVALID);
							return FloatBits::quiet_nan().get_val();
						}
					}
				}

				return {}; // No exceptional case
			}

			namespace powf_log
			{
				// Sollya: fpminimax(log2(1 + x)/x, 5, [|D...|], [-2^-8, 2^-7])
				inline constexpr double COEFFS[6] = {
					0x1.71547652b82fep0, -0x1.71547652b7a07p-1, 0x1.ec709dc458db1p-2, -0x1.715479c2266c9p-2, 0x1.2776ae1ddf8fp-2, -0x1.e7b2178870157p-3};

			} // namespace powf_log

			CCM_ALWAYS_INLINE float bounded_powf(float x, float y) noexcept
			{
				using DoubleBits = support::fp::FPBits<double>;
				using FloatBits	 = support::fp::FPBits<float>;
				const FloatBits base_bits(x);
				if (!pow_grid_eligible(base_bits, FloatBits(y)))
				{
					return 0;
				}

				const auto fraction = base_bits.get_mantissa();
				const auto i		= fraction >> (FloatBits::fraction_length - 7); // Top seven bits index the reciprocal table.
				const auto m		= FloatBits(fraction | FloatBits(1.0F).uintval()).get_val();
				const double e		= base_bits.get_exponent();
				const double dx		= static_cast<double>(m) * support::constants::RD[i] - 1;
				const double p		= pow_quintic<0, true>(dx, dx * dx, powf_log::COEFFS);
				const double s		= e + support::constants::LOG2_R[i] + dx * p;

				constexpr double bias = 0x1.8p52; // Unit spacing on both sides.
				const double scaled	  = (static_cast<double>(y) * 64.0) * s;
				const double offset	  = scaled + bias;
				const double k		  = offset - bias;
				const double t		  = scaled - k;

				// The bias is divisible by 2^51, so the low bits encode k modulo 2^51 even for negative k.
				const cpp::uint64_t h = DoubleBits(offset).uintval();
				const cpp::uint64_t hi =
					DoubleBits(support::constants::EXP2_MID1[static_cast<unsigned>(h) & 63].hi).uintval() + ((h & ~cpp::uint64_t{63}) << 46);
				const auto v = pow_quintic<0, true>(t, t * t, POW_EXP2_COEFFS) * DoubleBits(hi).get_val();

				// The error bound in tools/proofs/math/power/small_powers.py requires a retry within 8192 binary64 ulps of a float or midpoint.
				constexpr cpp::uint32_t mask = (1U << 28) - 1;
				const auto b				 = static_cast<cpp::uint32_t>(DoubleBits(v).uintval());
				return ((b + 8192) & mask) <= 16384 ? 0 : static_cast<float>(v);
			}

			constexpr float powf_impl(float x, float y)
			{
				using FloatBits	 = support::fp::FPBits<float>;
				using DoubleBits = support::fp::FPBits<double>;

				FloatBits xbits(x);
				FloatBits ybits(y);

				cpp::uint32_t x_u  = xbits.uintval();
				int ex			   = -FloatBits::exponent_bias;
				cpp::uint64_t sign = 0;

				// Check for exceptional cases
				if (auto exceptional_case = handle_exceptional_cases(x, y, xbits, ybits, x_u, ex, sign); CCM_UNLIKELY(exceptional_case.has_value()))
				{
					return *exceptional_case; // NOLINT(bugprone-unchecked-optional-access) guarded by has_value() above
				}

				if ((x_u & ~FloatBits::sign_mask) == support::bit_cast<cpp::uint32_t>(1.0F))
				{
					return sign == 0 ? 1.0F : -1.0F;
				}

				// A numerator at most 150 needs only eight significant bits, leaving 16 trailing zeros.
				if ((ybits.uintval() & 0x0000'ffffU) == 0 && y >= -150.0F && y <= 150.0F)
				{
					const int k = pow_kernel_detail::fraction_bits(ybits);
					if (k <= 7)
					{
						const int shift = k > 0 ? k : 0;
						const auto n	= static_cast<unsigned>((y < 0.0F ? -y : y) * static_cast<float>(1U << shift));
						if (n <= 150)
						{
							const DoubleBits base(static_cast<double>(xbits.abs().get_val()));
							if (const auto exact = pow_int_detail::exact_dyadic_power(base, ybits.is_neg(), n, shift, sign))
							{
								return narrow_powf(*exact);
							}
						}
					}
				}

				// x^y = 2^( y * log2(x) )
				//     = 2^( y * ( e_x + log2(m_x) ) )
				// First we compute log2(x) = e_x + log2(m_x)
				x_u = FloatBits(x).uintval();

				// Extract exponent field of x.
				ex += (x_u >> FloatBits::fraction_length); // NOLINT(bugprone-narrowing-conversions,cppcoreguidelines-narrowing-conversions)
				const auto e_x = static_cast<double>(ex);

				// Use the highest 7 fractional bits of m_x as the index for look up tables.
				const cpp::uint32_t x_mant = x_u & FloatBits::fraction_mask;
				const int idx_x			   = static_cast<int>(x_mant >> (FloatBits::fraction_length - 7));

				// Add the hidden bit to the mantissa.
				// 1 <= m_x < 2
				const float m_x = support::bit_cast<float>(x_mant | 0x3f800000);

				// Reduced argument for log2(m_x):
				//   dx = r * m_x - 1.
				// The computation is exact, and -2^-8 <= dx < 2^-7.
				// Then m_x = (1 + dx) / r, and
				//   log2(m_x) = log2( (1 + dx) / r )
				//             = log2(1 + dx) - log2(r).
				const double dx = [&]()
				{
					if (pow_uses_runtime_fma())
					{
						return static_cast<double>(support::multiply_add(m_x, support::constants::R[static_cast<cpp::size_t>(idx_x)], -1.0F));
					}
					else
					{
						// The 24-bit mantissa times the 8-bit table factor is exact in double, saving a float FMA.
						return pow_madd(static_cast<double>(m_x), support::constants::RD[static_cast<cpp::size_t>(idx_x)], -1.0);
					}
				}();

				const double dx2 = dx * dx; // Exact
				const double p	 = pow_quintic(dx, dx2, powf_log::COEFFS);

				// s = e_x - log2(r) + dx * P(dx)
				// Approximation errors:
				//   |log2(x) - s| < ulp(e_x) + (bounds on dx) * (error bounds of P(dx))
				//                 = ulp(e_x) + 2^-7 * 2^-51
				//                 < 2^8 * 2^-52 + 2^-7 * 2^-43
				//                 ~ 2^-44 + 2^-50
				const double s = pow_madd(dx, p, support::constants::LOG2_R[static_cast<cpp::size_t>(idx_x)] + e_x);

				// To compute 2^(y * log2(x)), we break the exponent into 3 parts:
				//   y * log(2) = hi + mid + lo, where
				//   hi is an integer
				//   mid * 2^6 is an integer
				//   |lo| <= 2^-7
				// Then:
				//   x^y = 2^(y * log2(x)) = 2^hi * 2^mid * 2^lo,
				// In which 2^mid is obtained from a look-up table of size 2^6 = 64 elements,
				// and 2^lo ~ 1 + lo * P(lo).
				// Thus, we have:
				//   hi + mid = 2^-6 * round( 2^6 * y * log2(x) )
				// If we restrict the output such that |hi| < 150, (hi + mid) uses (8 + 6)
				// bits, hence, if we use double precision to perform
				//   round( 2^6 * y * log2(x))
				// the lo part is bounded by 2^-7 + 2^(-(52 - 14)) = 2^-7 + 2^-38

				// In the following computations:
				//   y6  = 2^6 * y
				//   hm  = 2^6 * (hi + mid) = round(2^6 * y * log2(x)) ~ round(y6 * s)
				//   lo6 = 2^6 * lo = 2^6 * (y - (hi + mid)) = y6 * log2(x) - hm.
				const auto y6	= static_cast<double>(y * 0x1.0p6F); // Exact.
				const double hm = support::fp::nearest_integer(s * y6);

				// lo6 = 2^6 * lo.
				const double lo6_hi = pow_madd(y6, e_x + LOG2_R_TD[static_cast<cpp::size_t>(idx_x)].hi, -hm); // Exact

				// Error bounds:
				//   | (y*log2(x) - hm * 2^-6 - lo) / y| < err(dx * p) + err(LOG2_R_TD.mid)
				//                                       < 2^-51 + 2^-75
				const double lo6 = pow_madd(y6, pow_madd(dx, p, LOG2_R_TD[static_cast<cpp::size_t>(idx_x)].mid), lo6_hi);

				// |2^(hi + mid) - exp2_hi_mid| <= ulp(exp2_hi_mid) / 2
				// Clamp the exponent part into a smaller range that fits double precision.
				// For those exponents that are out of range, the final conversion will round
				// them correctly to inf/max float or 0/min float accordingly.
				auto hm_i = static_cast<cpp::int64_t>(hm);
				hm_i	  = (hm_i > (1 << 15)) ? (1 << 15) : (hm_i < (-(1 << 15)) ? -(1 << 15) : hm_i); // NOLINT(readability-avoid-nested-conditional-operator)

				int const idx_y = static_cast<int>(hm_i & 0x3f);

				// 2^hi
				// The shift goes through uint64 because left-shifting a negative value is undefined
				// before C++20. The bit pattern is identical, matching the double kernel.
				cpp::int64_t exp_hi_i = static_cast<cpp::int64_t>(static_cast<cpp::uint64_t>(hm_i >> 6) << DoubleBits::fraction_length);

				// 2^mid
				// NOLINTNEXTLINE(bugprone-narrowing-conversions,cppcoreguidelines-narrowing-conversions)
				const cpp::int64_t exp_mid_i =
					static_cast<cpp::int64_t>(support::bit_cast<cpp::uint64_t>(support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)].hi));

				// (-1)^sign * 2^hi * 2^mid
				// Error <= 2^hi * 2^-53
				const cpp::uint64_t exp2_hi_mid_i = static_cast<cpp::uint64_t>(exp_hi_i + exp_mid_i) + sign;
				const double exp2_hi_mid		  = support::bit_cast<double>(exp2_hi_mid_i);

				// Degree-5 polynomial approximation P(lo6) ~ 2^(lo6 / 2^6) = 2^(lo).
				// Generated by Sollya with:
				// > P = fpminimax(2^(x/64), 5, [|1, D...|], [-2^-1, 2^-1]);
				// > dirtyinfnorm(2^(x/64) - P, [-0.5, 0.5]);
				// 0x1.a2b77e618f5c4c176fd11b7659016cde5de83cb72p-60
				const double lo6_sqr = lo6 * lo6;
				const double pp		 = pow_quintic(lo6, lo6_sqr, POW_EXP2_COEFFS);

				const double r = pp * exp2_hi_mid;

				// Ziv accuracy test
				const cpp::uint64_t r_u = support::bit_cast<cpp::uint64_t>(r);
				const float r_upper		= narrow_powf<false>(support::bit_cast<double>(r_u + error_tolerance));

				if (const float r_lower = narrow_powf<false>(support::bit_cast<double>(r_u - error_tolerance)); CCM_LIKELY(r_upper == r_lower))
				{
					// Check for overflow or underflow
					const auto magnitude = support::bit_cast<cpp::uint32_t>(r_upper) & ~FloatBits::sign_mask;
					if (CCM_UNLIKELY(magnitude <= support::bit_cast<cpp::uint32_t>(0x1p-126F) ||
									 magnitude >= support::bit_cast<cpp::uint32_t>(0x1.fffffep127F))) // Binary32 normal endpoints.
					{
						return narrow_powf(r);
					}

					return r_upper;
				}

#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
				return pow_wide<float>(static_cast<double>(m_x), ex, static_cast<double>(y), static_cast<int>(hm_i / 64), sign);
#else

				// Scale lower part of 2^(hi + mid)
				DoubleDouble exp2_hi_mid_dd{};
				if (idx_y != 0)
				{
					const auto mid	  = support::bit_cast<cpp::uint64_t>(support::constants::EXP2_MID1[static_cast<cpp::size_t>(idx_y)].mid);
					exp2_hi_mid_dd.lo = support::bit_cast<double>(static_cast<cpp::uint64_t>(exp_hi_i) + mid + sign);
				}

				exp2_hi_mid_dd.hi = exp2_hi_mid;

				const double r_dd = powf_double_double(idx_x, dx, y6, lo6_hi, exp2_hi_mid_dd);

				return narrow_powf(r_dd);
#endif
			}

		} // namespace internal::impl

		constexpr float powf_impl(float base, float exp) noexcept // NOLINT(bugprone-exception-escape)
		{
			return internal::impl::powf_impl(base, exp);
		}
	} // namespace gen::impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
