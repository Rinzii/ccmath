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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/config/powl_policy.hpp"
#include "../../../__internal/config/type_support.hpp" // IWYU pragma: keep
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/types/sign.hpp"
#include "pow_impl.hpp"

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
	#include "../../../__internal/support/fenv/fenv_support.hpp"
	#include "../../../__internal/support/fenv/host_fenv.hpp"
	#include "../../compare/__isnan/kernel.hpp"

	#include <cerrno>
#endif

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
	#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
	#include "../../../__internal/support/is_constant_evaluated.hpp"
	#include "../../../__internal/types/number_pair.hpp"
	#include "../../compare/__isinf/kernel.hpp"
	#include "powl_ld80_kernel.hpp"
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
	#include "../../../__internal/math/expo/extended.hpp"
	#include "../../../__internal/support/is_constant_evaluated.hpp"
	#include "../../../__internal/types/normalized_float.hpp"
	#include "../__sqrt/kernel.hpp"
#endif

#include <cfloat>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		namespace internal
		{
			namespace powl_bits
			{
				using PowlFPBits_t = support::fp::FPBits<long double>;

				template <typename Storage>
				constexpr bool storage_is_zero(Storage value) noexcept
				{
					return value == Storage{};
				}

				template <typename Storage>
				constexpr int storage_countr_zero(Storage value) noexcept
				{
					if (storage_is_zero(value))
					{
						return cpp::numeric_limits<Storage>::digits;
					}

					return support::countr_zero(value);
				}

				template <typename Storage>
				constexpr bool storage_fits_shifted_int64(Storage unit, int scale) noexcept
				{
					if (scale < 0 || scale > 62)
					{
						return false;
					}

					if (scale == 0)
					{
						return unit <= static_cast<Storage>(cpp::numeric_limits<cpp::int64_t>::max());
					}

					const Storage limit = static_cast<Storage>(1) << static_cast<unsigned>(62 - scale);
					return unit <= limit;
				}

				template <typename Storage>
				constexpr cpp::int64_t storage_to_int64_magnitude(Storage unit, int scale) noexcept
				{
					if (scale == 0)
					{
						return static_cast<cpp::int64_t>(unit);
					}

					return static_cast<cpp::int64_t>(unit) << static_cast<unsigned>(scale);
				}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
				constexpr typename PowlFPBits_t::storage_type float80_unit_mantissa(const PowlFPBits_t & bits) noexcept
				{
					typename PowlFPBits_t::storage_type mantissa = bits.get_explicit_mantissa();
					if (bits.get_implicit_bit())
					{
						mantissa |= PowlFPBits_t::EXPLICIT_BIT_MASK;
					}

					return mantissa;
				}

				constexpr bool is_integer_float80_bits(const PowlFPBits_t & bits) noexcept
				{
					if (bits.is_nan() || bits.is_inf())
					{
						return false;
					}

					if (bits.is_zero())
					{
						return true;
					}

					const typename PowlFPBits_t::storage_type mantissa = float80_unit_mantissa(bits);
					if (storage_is_zero(mantissa))
					{
						return true;
					}

					const int exponent		 = bits.get_explicit_exponent();
					const int trailing_zeros = storage_countr_zero(mantissa);
					return exponent + trailing_zeros >= static_cast<int>(PowlFPBits_t::fraction_length);
				}

				constexpr bool is_odd_integer_float80_bits(const PowlFPBits_t & bits) noexcept
				{
					if (!is_integer_float80_bits(bits))
					{
						return false;
					}

					if (bits.is_zero())
					{
						return false;
					}

					const typename PowlFPBits_t::storage_type mantissa = float80_unit_mantissa(bits);
					const int exponent								   = bits.get_explicit_exponent();
					const int trailing_zeros						   = storage_countr_zero(mantissa);
					return exponent + trailing_zeros == static_cast<int>(PowlFPBits_t::fraction_length);
				}

				constexpr bool try_extract_int64(const PowlFPBits_t & bits, cpp::int64_t & out) noexcept;
#endif

				constexpr bool is_integer(const PowlFPBits_t & bits) noexcept
				{
#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
					return is_integer_float80_bits(bits);
#else
					if (bits.is_nan() || bits.is_inf())
					{
						return false;
					}

					if (bits.is_zero())
					{
						return true;
					}

					const int exponent								   = bits.get_explicit_exponent();
					const typename PowlFPBits_t::storage_type mantissa = bits.get_explicit_mantissa();
					if (storage_is_zero(mantissa))
					{
						return true;
					}

					const int trailing_zeros = storage_countr_zero(mantissa);
					return exponent + trailing_zeros >= static_cast<int>(PowlFPBits_t::fraction_length);
#endif
				}

				constexpr bool is_odd_integer(const PowlFPBits_t & bits) noexcept
				{
#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
					cpp::int64_t magnitude = 0;
					if (try_extract_int64(bits, magnitude))
					{
						return (magnitude & 1) != 0;
					}

					return is_odd_integer_float80_bits(bits);
#else
					if (!is_integer(bits))
					{
						return false;
					}

					if (bits.is_zero())
					{
						return false;
					}

					const int exponent								   = bits.get_explicit_exponent();
					const typename PowlFPBits_t::storage_type mantissa = bits.get_explicit_mantissa();
					const int trailing_zeros						   = storage_countr_zero(mantissa);
					return exponent + trailing_zeros == static_cast<int>(PowlFPBits_t::fraction_length);
#endif
				}

				inline constexpr cpp::int64_t kBoundedExponentMax = (cpp::int64_t{1} << 62) - 1;

				constexpr bool try_extract_int64(const PowlFPBits_t & bits, cpp::int64_t & out) noexcept
				{
					if (bits.is_nan() || bits.is_inf())
					{
						return false;
					}

					if (bits.is_zero())
					{
						out = 0;
						return true;
					}

					if (!is_integer(bits))
					{
						return false;
					}

					const int exponent = bits.get_explicit_exponent();
#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
					typename PowlFPBits_t::storage_type mantissa = bits.get_explicit_mantissa();
					if (bits.get_implicit_bit())
					{
						mantissa |= PowlFPBits_t::EXPLICIT_BIT_MASK;
					}

					const int trailing_zeros = storage_countr_zero(mantissa);
					const int scale			 = exponent + trailing_zeros - static_cast<int>(PowlFPBits_t::fraction_length);
#else
					PowlFPBits_t::storage_type mantissa = bits.get_explicit_mantissa();
					const int trailing_zeros			= storage_countr_zero(mantissa);
					const int scale						= exponent + trailing_zeros - static_cast<int>(PowlFPBits_t::fraction_length);
#endif
					if (scale < 0)
					{
						return false;
					}

					mantissa >>= static_cast<unsigned>(trailing_zeros);
					if (!storage_fits_shifted_int64(mantissa, scale))
					{
						return false;
					}

					const cpp::int64_t magnitude = storage_to_int64_magnitude(mantissa, scale);
					if (magnitude > kBoundedExponentMax)
					{
						return false;
					}

					out = bits.is_neg() ? -magnitude : magnitude;
					return true;
				}

				constexpr bool is_integer(long double val) noexcept
				{
					return is_integer(PowlFPBits_t(val));
				}

				constexpr bool is_odd_integer(long double val) noexcept
				{
					return is_odd_integer(PowlFPBits_t(val));
				}

				constexpr bool try_extract_int64(long double val, cpp::int64_t & out) noexcept
				{
					return try_extract_int64(PowlFPBits_t(val), out);
				}

				constexpr bool try_bounded_integer(PowlFPBits_t base, PowlFPBits_t exp, cpp::int64_t & integer) noexcept
				{
					if (!try_extract_int64(exp, integer))
					{
						return false;
					}

					if (integer == -1 || support::has_single_bit(base.get_explicit_mantissa()))
					{
						return true;
					}

					const int binade			= base.get_explicit_exponent();
					const long double magnitude = exp.abs().get_val();
					return static_cast<long double>(binade) * magnitude > LDBL_MIN_EXP && static_cast<long double>(binade + 1) * magnitude < LDBL_MAX_EXP;
				}

			} // namespace powl_bits

			namespace impl
			{
				using PowlFPBits_t = support::fp::FPBits<long double>;
				using Sign		   = types::Sign;

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT128
				// A binary128 significand cannot contain an odd 128th power above one since 3^128 > 2^113.
				constexpr long double powl_binary128(long double x, long double y, bool negative) noexcept
				{
					using Wide		= types::DyadicFloat<256>;
					const Sign sign = negative ? Sign::NEG : Sign::POS;
					if (x == 1)
					{
						return negative ? -1.0L : 1.0L;
					}

					if (y == 1.0L)
					{
						return negative ? -x : x;
					}

					if (y == 0.5L)
					{
						return gen::sqrt_gen(x);
					}

					const long double ay = PowlFPBits_t(y).abs().get_val();
					const bool grows	 = (x > 1) == (y > 0);

					// Even the binary128 neighbor below one is at least 2^-113 away.
					if (ay >= 0x1p128L)
					{
						return grows ? support::fp::overflow_result<long double>(sign) : support::fp::underflow_result<long double>(sign);
					}

					// Since |log2(x)| <= 16494, the correction is smaller than half a binary128 ulp at one.
					if (ay < 0x1p-131L)
					{
						return support::fp::round_with_small_correction(1.0L, grows ? Sign::POS : Sign::NEG);
					}

					// Six exact square roots cover multiples of 1/64. Bound the resulting integer exponent.
					constexpr int max_power = 32768;
					if (ay <= max_power && powl_bits::is_integer(ay * 64))
					{
						long double base = x;
						long double n	 = ay;

						// Each root doubles the exponent without exceeding max_power.
						while (n <= max_power / 2 && !powl_bits::is_integer(n))
						{
							const long double root = gen::sqrt_gen(base);
							if (!quick_sub(quick_mul(Wide{root}, Wide{root}), Wide{base}).mantissa.is_zero())
							{
								break;
							}

							base = root;
							n *= 2;
						}

						if (powl_bits::is_integer(n))
						{
							// Even the final square in pow_n has exponent below 65536 * 16495, within a signed 32-bit int.
							Wide value = pow_n(Wide{base}, static_cast<unsigned>(n));
							if (y < 0)
							{
								value = rounded_div(Wide{1.0L}, value);
							}

							value.sign = sign;
							return value.generic_as<long double, true>();
						}
					}

					// The working-precision logarithm only selects the scale. Compute the residual at 256 bits.
					namespace ext		= ::ccm::_internal::impl::extended;
					const long double p = y * ext::logarithm<ext::Logarithm::binary>(x);

					// One bit past the binary128 exponent range allows for error in p.
					if (p >= 16385)
					{
						return support::fp::overflow_result<long double>(sign);
					}

					// One bit below the binary128 zero tie at 2^-16495.
					if (p <= -16496)
					{
						return support::fp::underflow_result<long double>(sign);
					}

					const int scale = static_cast<int>(p + (p < 0 ? -0.5L : 0.5L));
					types::NormalizedFloat<long double> norm(x);
					const int exponent = norm.exponent;
					norm.exponent	   = 0;
					const auto power   = gen::impl::internal::impl::pow_wide_value(static_cast<long double>(norm), exponent, y, scale, negative);
					return power.generic_as<long double, true>();
				}
#endif

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80

				// Double-double (compensated) arithmetic for integer powers. Naive exponentiation by
				// squaring loses the bits past the 64-bit significand on every multiply, which for large
				// |exp| (e.g. 10^1000) drifts well past the 4 ULP budget. Accumulating the squaring in a
				// long double pair keeps a ~128-bit running product and rounds once at the end.
				namespace powl_dd
				{
					using Pair = types::NumberPair<long double>;

					// The Veltkamp split inside exact_mult multiplies its operand by 2^33, which overflows
					// to infinity once the operand approaches LDBL_MAX. Above this magnitude the running
					// product is already saturating toward overflow/underflow where the compensation tail is
					// irrelevant, so we fall back to a plain product to avoid NaN contamination.
					inline constexpr long double kSplitSafe = 0x1.0p16300L;

					constexpr long double abs_ld(long double x) noexcept
					{
						return x < 0.0L ? -x : x;
					}

					constexpr Pair mul(const Pair & a, const Pair & b) noexcept
					{
						const long double hi = a.hi * b.hi;

						// Once the product overflows (or contaminates with NaN) the exact-mult split would
						// produce inf - inf = NaN, so propagate a clean infinity instead.
						if (gen::isinf_gen(hi) || gen::isnan_gen(hi))
						{
							return Pair{hi, 0.0L};
						}

						if (abs_ld(a.hi) >= kSplitSafe || abs_ld(b.hi) >= kSplitSafe)
						{
							return Pair{hi, 0.0L};
						}

						Pair p = bit80::powl_ld80_detail::exact_mult(a.hi, b.hi);
						p.lo += a.hi * b.lo + a.lo * b.hi;
						return bit80::powl_ld80_detail::exact_add(p.hi, p.lo);
					}

					// base^e for e > 0, accumulated as a double-double.
					constexpr Pair ipow(long double base, cpp::uint64_t e) noexcept
					{
						Pair result{1.0L, 0.0L};
						Pair factor{base, 0.0L};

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

					// 1 / (p.hi + p.lo) refined to long double precision via one Newton step.
					constexpr long double reciprocal(const Pair & p) noexcept
					{
						const long double r0 = 1.0L / p.hi;
						if (r0 == 0.0L || gen::isinf_gen(r0) || gen::isnan_gen(r0))
						{
							return r0;
						}

						// p.hi near LDBL_MAX would overflow the split. r0 alone is already within an ULP.
						if (abs_ld(p.hi) >= kSplitSafe)
						{
							return r0;
						}

						const Pair pr		  = bit80::powl_ld80_detail::exact_mult(p.hi, r0);
						const long double res = ((1.0L - pr.hi) - pr.lo) - p.lo * r0;
						return r0 + r0 * res;
					}
				} // namespace powl_dd
#endif

				constexpr long double powl_bounded_integer(long double base, cpp::int64_t exp) noexcept // NOLINT(misc-no-recursion)
				{
					if (exp == 0)
					{
						return 1.0L;
					}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
					const cpp::uint64_t magnitude = exp < 0 ? static_cast<cpp::uint64_t>(-(exp + 1)) + 1U : static_cast<cpp::uint64_t>(exp);
					const powl_dd::Pair p		  = powl_dd::ipow(base, magnitude);
					if (exp < 0)
					{
						return powl_dd::reciprocal(p);
					}

					return p.hi + p.lo;
#else
					if (exp < 0)
					{
						return 1.0L / powl_bounded_integer(base, -exp);
					}

					long double result = 1.0L;
					long double factor = base;
					cpp::uint64_t e	   = static_cast<cpp::uint64_t>(exp);

					while (e > 0)
					{
						if ((e & 1U) != 0U)
						{
							result *= factor;
						}

						if (e > 1U)
						{
							factor *= factor;
						}

						e >>= 1U;
					}

					return result;
#endif
				}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
				inline constexpr long double kPowlHugeExponentThreshold =
					2.0L * static_cast<long double>(-LDBL_MIN_EXP + LDBL_MANT_DIG + 1) / static_cast<long double>(LDBL_EPSILON);

				namespace bit80
				{
					constexpr long double powl_calc_80bits(long double working_base, long double exp, bool result_is_neg) noexcept
					{
						const PowlFPBits_t base_bits(working_base);
						const PowlFPBits_t exp_bits(exp);
						long double working_exp = exp;
						const auto sign			= result_is_neg ? Sign::NEG : Sign::POS;

						cpp::int64_t int_exp = 0;

						// Forming the positive denominator first can lose a representable reciprocal at either end of the exponent range.
						if (powl_bits::try_bounded_integer(base_bits, exp_bits, int_exp))
						{
							const auto mant = base_bits.get_explicit_mantissa();
							const int zeros = powl_bits::storage_countr_zero(mant);

							// A power of two can have an exact tiny reciprocal even when the positive power overflows.
							if ((mant >> zeros) == 1)
							{
								const int e				= base_bits.get_explicit_exponent() - static_cast<int>(PowlFPBits_t::fraction_length) + zeros;
								const long double scale = static_cast<long double>(e) * exp;
								if (scale >= LDBL_MAX_EXP)
								{
									return support::fp::overflow_result<long double>(sign);
								}

								if (scale < LDBL_MIN_EXP - LDBL_MANT_DIG)
								{
									return support::fp::underflow_result<long double>(sign);
								}

								return _internal::impl::ldexp_impl(result_is_neg ? -1.0L : 1.0L, static_cast<int>(scale));
							}

							if (int_exp == -1)
							{
								if (working_base <= 0x1p-16384L)
								{
									return support::fp::overflow_result<long double>(sign);
								}

								return (result_is_neg ? -1.0L : 1.0L) / working_base;
							}

							const long double result = powl_bounded_integer(working_base, int_exp);

							// Retry nonnormal results so the general kernel handles directed rounding.
							if (const PowlFPBits_t r_bits(result); r_bits.is_finite() && !r_bits.is_zero() && !r_bits.is_subnormal())
							{
								return result_is_neg ? -result : result;
							}
						}

						const PowlFPBits_t exp_abs_bits(exp);
						const long double exp_abs = exp_abs_bits.abs().get_val();
						if (exp_abs > kPowlHugeExponentThreshold)
						{
							working_exp = exp_abs_bits.is_neg() ? -0x1.0p100L : 0x1.0p100L;
						}

						return bit80::powl_ld80_general_finite(working_base, working_exp, sign);
					}
				} // namespace bit80
#endif

#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
				constexpr long double powl_wide(long double base, long double exp) noexcept
				{
					const PowlFPBits_t exp_bits(exp);
					const PowlFPBits_t base_bits(base);
					const bool one = exp_bits.is_zero() || base_bits.uintval() == PowlFPBits_t(1.0L).uintval();
					if (base_bits.is_nan() || exp_bits.is_nan())
					{
						const auto nan = support::fp::nan_from_inputs(base, exp);
						return one ? 1.0L : nan;
					}

					if (one)
					{
						return 1.0L;
					}

					if (base_bits.is_zero())
					{
						const bool out_is_neg = base_bits.is_neg() && powl_bits::is_odd_integer(exp_bits);
						if (exp_bits.is_neg())
						{
							return gen::impl::internal::impl::pow_kernel_detail::negative_power_of_zero(exp_bits, out_is_neg);
						}

						return out_is_neg ? -0.0L : 0.0L;
					}

					if (exp_bits.is_inf())
					{
						const long double base_abs = base_bits.abs().get_val();

						if (base_abs == 1.0L)
						{
							return 1.0L;
						}

						if (exp_bits.is_neg())
						{
							return base_abs < 1.0L ? cpp::numeric_limits<long double>::infinity() : 0.0L;
						}

						return base_abs < 1.0L ? 0.0L : cpp::numeric_limits<long double>::infinity();
					}

					if (base_bits.is_inf())
					{
						// glibc libm: |−inf|^y for non-integer y is +inf when y > 0 and +0 when y < 0.
						const bool out_is_neg = base_bits.is_neg() && powl_bits::is_odd_integer(exp_bits);
						if (exp_bits.is_neg())
						{
							return out_is_neg ? -0.0L : 0.0L;
						}

						return PowlFPBits_t::inf(out_is_neg ? Sign::NEG : Sign::POS).get_val();
					}

					if (base_bits.is_neg() && !powl_bits::is_integer(exp))
					{
						support::fenv::report_error(EDOM, CCM_FE_INVALID);
						return cpp::numeric_limits<long double>::quiet_NaN();
					}

					const bool negative			= base_bits.is_neg() && powl_bits::is_odd_integer(exp_bits);
					const long double magnitude = base_bits.abs().get_val();
					if (const auto exact = gen::impl::internal::impl::pow_int_detail::exact_tiny_power(base_bits, exp))
					{
						return negative ? -*exact : *exact;
					}

	#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
					return bit80::powl_calc_80bits(magnitude, exp, negative);
	#else
					return powl_binary128(magnitude, exp, negative);
	#endif
				}
#endif

				constexpr long double powl_impl(long double base, long double exp) noexcept
				{
#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT64
					// long double is a double alias. Same kernel as pow, not extended precision.
					return static_cast<long double>(::ccm::_internal::gen::impl::pow_impl(static_cast<double>(base), static_cast<double>(exp)));
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
					const long double result = powl_wide(base, exp);
					if (support::is_constant_evaluated())
					{
						gen::impl::internal::impl::pow_int_detail::check_range(base, exp, result);
					}

					return result;
#else
					if constexpr (config::reduced_precision_powl_fallback_enabled())
					{
						return static_cast<long double>(::ccm::_internal::gen::impl::pow_impl(static_cast<double>(base), static_cast<double>(exp)));
					}
					return cpp::numeric_limits<long double>::quiet_NaN();
#endif
				}

			} // namespace impl
		} // namespace internal

		// Native binary80 and binary128 share the same exceptional cases.
		constexpr long double powl_gen(long double base, long double exp) noexcept
		{
			return support::fp::deterministic_result(internal::impl::powl_impl(base, exp), base, exp);
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
