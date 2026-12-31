#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/dyadic_float.hpp"
#include "approx.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		template <typename T>
		[[nodiscard]] constexpr T logaddexp_wide(T hi, T lo) noexcept
		{
			constexpr int precision = cpp::numeric_limits<T>::digits <= 64 ? 256 : 384;
			using Wide				= types::DyadicFloat<precision>;
			using types::approx_reciprocal;
			using types::mul_pow_2;
			using types::quick_add;
			using types::quick_mul;
			using types::quick_sub;

			constexpr types::UInt<384> ln2_bits{
				{0x559552fb4afa1b11ULL, 0xe7b876206debac98ULL, 0x8a0d175b8baafa2bULL, 0x40f343267298b62dULL, 0xc9e3b39803f2f6afULL, 0xb17217f7d1cf79abULL}};
			constexpr Wide ln2{types::Sign::POS, -precision, ln2_bits >> (384 - precision)};

			const Wide leading{hi};
			if (hi == lo)
			{
				return quick_add(leading, ln2).template generic_as<T, true>();
			}

			const auto difference	= quick_sub(Wide{lo}, leading);
			const int shift			= difference.get_unbiased_exponent() + 17;
			const int squarings		= shift > 0 ? shift : 0;
			const auto reduced		= mul_pow_2(difference, -squarings);
			const int bits_per_term = -1 - reduced.get_unbiased_exponent();
			const auto degree		= static_cast<unsigned>((precision / bits_per_term) + 1);
			Wide weight{1.0};

			for (unsigned k = degree; k > 0; --k)
			{
				weight = quick_mul(weight, reduced);
				weight.mantissa.div_uint_half_times_pow_2(k, 0);
				weight = quick_add(Wide{1.0}, weight.normalize());
			}

			for (int i = 0; i < squarings; ++i)
			{
				weight = quick_mul(weight, weight);
			}

			const bool halve	   = weight.get_unbiased_exponent() >= -1;
			const auto numerator   = halve ? quick_sub(weight, Wide{1.0}) : weight;
			const auto denominator = quick_add(halve ? Wide{3.0} : Wide{2.0}, weight);
			const auto z		   = quick_mul(numerator, approx_reciprocal(denominator));

			const auto z2 = quick_mul(z, z);
			auto term	  = z;
			auto sum	  = z;

			for (unsigned k = 3; !term.mantissa.is_zero() && k <= precision; k += 2)
			{
				term = quick_mul(term, z2);
				if (term.exponent < z.exponent - precision)
				{
					break;
				}

				auto quotient = term;
				quotient.mantissa.div_uint_half_times_pow_2(k, 0);
				sum = quick_add(sum, quotient.normalize());
			}

			auto correction = mul_pow_2(sum, 1);
			if (halve)
			{
				correction = quick_add(ln2, correction);
			}

			return quick_add(leading, correction).template generic_as<T, true>();
		}

		template <typename T>
		[[nodiscard]] constexpr T logaddexp_tail(T hi) noexcept
		{
			if (hi == 0)
			{
				return support::fp::underflow_result<T>();
			}

			if (hi == cpp::numeric_limits<T>::max() && support::fenv::rounding_mode_is_round_up())
			{
				return support::fp::overflow_result<T>();
			}

			return support::fp::round_with_small_correction(hi, types::Sign::POS);
		}
	} // namespace impl

	namespace gen
	{
		template <typename T>
		[[nodiscard]] constexpr T logaddexp_gen(T x, T y) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			if (Bits{x}.is_nan() || Bits{y}.is_nan())
			{
				return support::fp::nan_from_inputs(x, y);
			}

			const T hi = x < y ? y : x;
			T lo	   = x < y ? x : y;
			if (Bits{hi}.is_inf() || Bits{lo}.is_inf())
			{
				return hi;
			}

			constexpr int digits = cpp::numeric_limits<T>::digits;
			const int exponent	 = Bits{hi}.get_exponent();
			if (exponent > digits || Bits{lo}.get_exponent() > digits)
			{
				return _internal::impl::logaddexp_tail(hi);
			}

			if (!support::is_constant_evaluated())
			{
				lo = support::fp::rounding_barrier(lo);
			}

			const T cutoff = static_cast<T>(digits + 1 - exponent) * static_cast<T>(0x1.64p-1);
			if (hi - lo >= cutoff)
			{
				return _internal::impl::logaddexp_tail(hi);
			}

			if constexpr (digits <= cpp::numeric_limits<double>::digits)
			{
				if (support::fenv::rounding_mode_is_round_to_nearest())
				{
					const auto difference = types::two_sum(static_cast<double>(lo), -static_cast<double>(hi));
					const bool scaled	  = difference.hi < -512.0;
					const auto correction = scaled ? _internal::impl::logaddexp_weight(difference, 512) : _internal::impl::logaddexp_correction(difference);

					const double scale	  = scaled ? 0x1p512 : 1.0;
					const auto sum		  = types::two_sum(static_cast<double>(hi) * scale, correction.hi);
					const double residual = sum.lo + correction.lo;
					const double error	  = (correction.hi * 0x1p-60) + (support::fp::FPBits<double>::abs_value(sum.hi) * 0x1p-103);

					const auto endpoint = [high = sum.hi](double low)
					{
						if constexpr (digits < cpp::numeric_limits<double>::digits)
						{
							return types::add_round_to_odd(high, low);
						}
						else
						{
							return high + low;
						}
					};

					const double lower		= endpoint(residual - error);
					const double upper		= endpoint(residual + error);
					const double scaled_min = static_cast<double>(cpp::numeric_limits<T>::min()) * scale;
					if ((lower > scaled_min || upper < -scaled_min) && static_cast<T>(lower) == static_cast<T>(upper))
					{
						return static_cast<T>(scaled ? lower * 0x1p-512 : lower);
					}
				}
			}

			return _internal::impl::logaddexp_wide(hi, lo);
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE
