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

#include "../../config/abi.hpp"
#include "../../config/arch/targets/arm.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../math/accel/scalar.hpp"
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/attributes/never_inline.hpp"
#include "../../predef/likely.hpp"
#include "../../predef/optimization.hpp"
#include "../../predef/unlikely.hpp"
#include "../../types/big_int.hpp"
#include "../../types/dyadic_float.hpp"
#include "../../types/sign.hpp"
#include "../bit_cast.hpp"
#include "../bits.hpp"
#include "../fenv/fenv_support.hpp"
#include "../fenv/host_fenv.hpp"
#include "../fenv/rounding_mode.hpp"
#include "../is_constant_evaluated.hpp"
#include "../unreachable.hpp"
#include "directional_rounding_utils.hpp"
#include "fp_bits.hpp"
#include "narrow_eval.hpp"
#include "range_result.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		namespace fma_internal
		{
#ifdef CCMATH_RUNTIME_FMA
			// These exponent limits keep the product and any nonzero sum normal even after cancellation.
			template <typename T>
			[[nodiscard]] constexpr bool in_hardware_range(T x) noexcept
			{
				using Bits			= FPBits<T>;
				constexpr int limit = (Bits::exponent_bias - 1) / 2 - Bits::fraction_length;
				const Bits bits(x);
				return bits.is_zero() || static_cast<unsigned>(bits.get_exponent() + limit) <= 2U * limit;
			}

			template <typename T>
			[[nodiscard]] inline bool can_use_hardware_fma(T x, T y, T z) noexcept
			{
	#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
				// The software FMA honors the configured mode even if MXCSR differs.
				if (_MM_GET_ROUNDING_MODE() != _MM_ROUND_NEAREST)
				{
					return false;
				}
	#endif
				return cpu_features().fma && in_hardware_range(x) && in_hardware_range(y) && in_hardware_range(z);
			}
#endif

			template <typename T>
			inline constexpr bool tininess_before =
#ifdef CCM_TARGET_ARCH_ARM
				sizeof(T) <= sizeof(double) ||
#endif
				cpp::numeric_limits<T>::tinyness_before;

			template <typename Int>
			[[nodiscard]] constexpr bool int_is_zero(const Int & value)
			{
				if constexpr (cpp::is_integral_v<Int>)
				{
					return value == Int(0);
				}
				else
				{
					return value.is_zero();
				}
			}

			template <typename Int>
			[[nodiscard]] constexpr int int_bit_width(const Int & value)
			{
				if (int_is_zero(value))
				{
					return 0;
				}

				return bit_width(value);
			}

			template <typename Int>
			[[nodiscard]] constexpr bool int_get_bit(const Int & value, int index)
			{
				if (index < 0)
				{
					return false;
				}

				if constexpr (cpp::is_integral_v<Int>)
				{
					return ((value >> index) & Int(1)) != Int(0);
				}
				else
				{
					return value.get_bit(static_cast<cpp::size_t>(index));
				}
			}

			template <typename Int>
			[[nodiscard]] constexpr bool lower_bits_nonzero(const Int & value, int bit_count)
			{
				if (bit_count <= 0)
				{
					return false;
				}

				constexpr int DIGITS = cpp::numeric_limits<Int>::digits;
				if (bit_count >= DIGITS)
				{
					return !int_is_zero(value);
				}

				if constexpr (cpp::is_integral_v<Int>)
				{
					const Int mask = (Int{1} << bit_count) - Int{1};
					return (value & mask) != Int{0};
				}
				else
				{
					return support::countr_zero(value) < bit_count;
				}
			}

			template <typename Int>
			[[nodiscard]] constexpr bool shift_right_with_sticky(int shift_length, Int & value)
			{
				if (shift_length <= 0 || int_is_zero(value))
				{
					return false;
				}

				constexpr int DIGITS = cpp::numeric_limits<Int>::digits;
				if (shift_length >= DIGITS)
				{
					value = Int{0};
					return true;
				}

				const bool sticky_bits = lower_bits_nonzero(value, shift_length);
				value >>= static_cast<cpp::size_t>(shift_length);
				return sticky_bits;
			}

			template <typename T>
			struct fixed_fma_traits;

			template <>
			struct fixed_fma_traits<float>
			{
				using product_int					  = cpp::uint64_t;
				using acc_int						  = types::UInt<128>;
				static constexpr int precision_bits	  = 24;
				static constexpr int accumulator_bits = 96;
			};

			template <>
			struct fixed_fma_traits<double>
			{
				using product_int					  = types::UInt<128>;
				using acc_int						  = types::UInt<256>;
				static constexpr int precision_bits	  = 53;
				static constexpr int accumulator_bits = 212;
			};

			template <typename T>
			inline constexpr bool has_fixed_fma_kernel_v = cpp::is_same_v<T, float> || cpp::is_same_v<T, double>;

			template <typename T>
			struct decoded_operand
			{
				using storage_type = typename FPBits<T>::storage_type;

				types::Sign sign	  = types::Sign::POS;
				storage_type mantissa = 0;
				int width			  = 0;
				int lsb_exponent	  = 0;
				int top_exponent	  = 0;
			};

			template <typename T>
			[[nodiscard]] constexpr decoded_operand<T> decode_finite_nonzero(const FPBits<T> & bits)
			{
				decoded_operand<T> decoded{};
				decoded.sign		 = bits.sign();
				decoded.mantissa	 = bits.get_explicit_mantissa();
				decoded.width		 = bit_width(decoded.mantissa);
				decoded.lsb_exponent = bits.get_explicit_exponent() - static_cast<int>(FPBits<T>::fraction_length);
				decoded.top_exponent = decoded.lsb_exponent + decoded.width - 1;
				return decoded;
			}

			template <typename T, bool ShouldSignalExceptions>
			[[nodiscard]] constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> wide_fma(T x, T y, T z);

			template <typename T>
			[[nodiscard]] constexpr T propagate_quiet_nan(const FPBits<T> & bits)
			{
				return FPBits<T>::quiet_nan(bits.sign(), bits.get_mantissa()).get_val();
			}

			template <typename T, bool ShouldSignalExceptions>
			[[nodiscard]] constexpr bool special_case_fma(const FPBits<T> & x_bits, const FPBits<T> & y_bits, const FPBits<T> & z_bits, T & result)
			{
				using Sign = types::Sign;

				if (CCM_UNLIKELY(x_bits.is_nan() || y_bits.is_nan() || z_bits.is_nan()))
				{
					if constexpr (ShouldSignalExceptions)
					{
						// Some FMA instructions skip invalid for 0 times infinity if the addend is a quiet NaN.
						const bool invalid_product = (x_bits.is_zero() && y_bits.is_inf()) || (x_bits.is_inf() && y_bits.is_zero());
						if (invalid_product)
						{
							fenv::set_errno_if_required(EDOM);
						}

						if (invalid_product || x_bits.is_signaling_nan() || y_bits.is_signaling_nan() || z_bits.is_signaling_nan())
						{
							fenv::raise_except_if_required(CCM_FE_INVALID);
						}
					}

					if constexpr (deterministic_math)
					{
						const auto & first_nan = x_bits.is_nan() ? x_bits : (y_bits.is_nan() ? y_bits : z_bits);
						result				   = propagate_quiet_nan(first_nan);
					}
					else if (x_bits.is_quiet_nan())
					{
						result = propagate_quiet_nan(x_bits);
					}
					else if (y_bits.is_quiet_nan())
					{
						result = propagate_quiet_nan(y_bits);
					}
					else if (z_bits.is_quiet_nan())
					{
						result = propagate_quiet_nan(z_bits);
					}
					else
					{
						result = FPBits<T>::quiet_nan().get_val();
					}

					return true;
				}

				if (CCM_UNLIKELY(x_bits.is_inf() || y_bits.is_inf()))
				{
					const Sign product_sign = (x_bits.sign() == y_bits.sign()) ? Sign::POS : Sign::NEG;
					if (x_bits.is_zero() || y_bits.is_zero() || (z_bits.is_inf() && z_bits.sign() != product_sign))
					{
						if constexpr (ShouldSignalExceptions)
						{
							fenv::report_error(EDOM, CCM_FE_INVALID);
						}

						result = FPBits<T>::quiet_nan().get_val();
						return true;
					}

					result = FPBits<T>::inf(product_sign).get_val();
					return true;
				}

				if (CCM_UNLIKELY(z_bits.is_inf()))
				{
					result = z_bits.get_val();
					return true;
				}

				if (CCM_UNLIKELY(x_bits.is_zero() || y_bits.is_zero()))
				{
					const Sign product_sign = x_bits.sign() == y_bits.sign() ? Sign::POS : Sign::NEG;
					if (z_bits.is_zero())
					{
						Sign zero_sign = product_sign;
						if (product_sign != z_bits.sign())
						{
							zero_sign = (fenv::get_rounding_mode() == CCM_FE_DOWNWARD) ? Sign::NEG : Sign::POS;
						}

						result = FPBits<T>::zero(zero_sign).get_val();
					}
					else
					{
						result = z_bits.get_val();
					}

					return true;
				}

				return false;
			}

			template <typename T, typename Int, int ActiveBits, bool ShouldSignalExceptions>
			[[nodiscard]] constexpr T round_normalized(types::Sign sign, int base_exponent, Int mantissa, bool sticky_tail)
			{
				using OutFPBits	  = FPBits<T>;
				using StorageType = typename OutFPBits::storage_type;

				if (int_is_zero(mantissa))
				{
					return OutFPBits::zero(sign).get_val();
				}

				constexpr int FRACTION_BITS	   = static_cast<int>(OutFPBits::fraction_length);
				constexpr int PRECISION_BITS   = FRACTION_BITS + 1;
				constexpr int NORMAL_SHIFT	   = ActiveBits - PRECISION_BITS;
				constexpr int MIN_EXPONENT	   = 1 - OutFPBits::exponent_bias;
				constexpr int MIN_SUBNORMAL_LS = MIN_EXPONENT - FRACTION_BITS;
				const int top_exponent		   = base_exponent + (ActiveBits - 1);

				if (top_exponent > OutFPBits::exponent_bias)
				{
					if constexpr (ShouldSignalExceptions)
					{
						fenv::report_error(ERANGE, CCM_FE_OVERFLOW | CCM_FE_INEXACT);
					}

					switch (fenv::get_rounding_mode())
					{
					case CCM_FE_TONEAREST : return OutFPBits::inf(sign).get_val();
					case CCM_FE_TOWARDZERO: return OutFPBits::max_normal(sign).get_val();
					case CCM_FE_DOWNWARD:
						if (sign.is_pos())
						{
							return OutFPBits::max_normal(types::Sign::POS).get_val();
						}

						return OutFPBits::inf(types::Sign::NEG).get_val();
					case CCM_FE_UPWARD:
						if (sign.is_neg())
						{
							return OutFPBits::max_normal(types::Sign::NEG).get_val();
						}

						return OutFPBits::inf(types::Sign::POS).get_val();
					default: unreachable();
					}
				}

				StorageType out_biased_exponent = 0;
				StorageType out_mantissa		= 0;
				bool round_bit					= false;
				bool sticky_bit					= sticky_tail;
				bool unbounded_round_bit		= false;

				if (top_exponent >= MIN_EXPONENT)
				{
					out_biased_exponent = static_cast<StorageType>(top_exponent + OutFPBits::exponent_bias);
					round_bit			= int_get_bit(mantissa, NORMAL_SHIFT - 1);
					sticky_bit |= lower_bits_nonzero(mantissa, NORMAL_SHIFT - 1);
					out_mantissa = static_cast<StorageType>(mantissa >> static_cast<cpp::size_t>(NORMAL_SHIFT));
				}
				else
				{
					unbounded_round_bit		  = int_get_bit(mantissa, NORMAL_SHIFT - 1);
					const int subnormal_shift = MIN_SUBNORMAL_LS - base_exponent;

					if (subnormal_shift > ActiveBits)
					{
						sticky_bit = true;
					}
					else if (subnormal_shift == ActiveBits)
					{
						round_bit = int_get_bit(mantissa, ActiveBits - 1);
						sticky_bit |= lower_bits_nonzero(mantissa, ActiveBits - 1);
					}
					else
					{
						round_bit = int_get_bit(mantissa, subnormal_shift - 1);
						sticky_bit |= lower_bits_nonzero(mantissa, subnormal_shift - 1);
						out_mantissa = static_cast<StorageType>(mantissa >> static_cast<cpp::size_t>(subnormal_shift));
					}
				}

				const auto truncated = OutFPBits::create_value(sign, out_biased_exponent, out_mantissa);
				return round_significand<ShouldSignalExceptions, tininess_before<T>>(truncated, round_bit, sticky_bit, unbounded_round_bit);
			}

			template <typename T, bool ShouldSignalExceptions>
			[[nodiscard]] constexpr cpp::enable_if_t<has_fixed_fma_kernel_v<T>, T> fixed_fma(T x, T y, T z)
			{
				using Traits	  = fixed_fma_traits<T>;
				using FPBits	  = FPBits<T>;
				using StorageType = typename FPBits::storage_type;
				using ProductInt  = typename Traits::product_int;
				using AccInt	  = typename Traits::acc_int;
				using Sign		  = types::Sign;

				FPBits const x_bits(x);
				FPBits const y_bits(y);
				FPBits const z_bits(z);

				T special_result{};
				if (special_case_fma<T, ShouldSignalExceptions>(x_bits, y_bits, z_bits, special_result))
				{
					return special_result;
				}

				const auto x_value = decode_finite_nonzero<T>(x_bits);
				const auto y_value = decode_finite_nonzero<T>(y_bits);

				const ProductInt product_mantissa = ProductInt(x_value.mantissa) * ProductInt(y_value.mantissa);
				const int product_width			  = int_bit_width(product_mantissa);
				const int product_lsb_exponent	  = x_value.lsb_exponent + y_value.lsb_exponent;
				const int product_top_exponent	  = product_lsb_exponent + product_width - 1;
				const Sign product_sign			  = (x_value.sign == y_value.sign) ? Sign::POS : Sign::NEG;

				AccInt product_acc = AccInt(product_mantissa) << static_cast<cpp::size_t>(Traits::accumulator_bits - product_width);
				if (z_bits.is_zero())
				{
					const int product_base_exponent = product_top_exponent - (Traits::accumulator_bits - 1);
					return round_normalized<T, AccInt, Traits::accumulator_bits, ShouldSignalExceptions>(
						product_sign, product_base_exponent, product_acc, false);
				}

				const auto z_value = decode_finite_nonzero<T>(z_bits);
				AccInt z_acc	   = AccInt(StorageType(z_value.mantissa)) << static_cast<cpp::size_t>(Traits::accumulator_bits - z_value.width);

				bool product_sticky = false;
				bool z_sticky		= false;
				int base_exponent	= product_top_exponent - (Traits::accumulator_bits - 1);

				if (product_top_exponent > z_value.top_exponent)
				{
					z_sticky	  = shift_right_with_sticky(product_top_exponent - z_value.top_exponent, z_acc);
					base_exponent = product_top_exponent - (Traits::accumulator_bits - 1);
				}
				else if (z_value.top_exponent > product_top_exponent)
				{
					product_sticky = shift_right_with_sticky(z_value.top_exponent - product_top_exponent, product_acc);
					base_exponent  = z_value.top_exponent - (Traits::accumulator_bits - 1);
				}

				AccInt result_mantissa{0};
				bool sticky_tail = false;
				Sign result_sign = product_sign;

				if (product_sign == z_value.sign)
				{
					result_mantissa = product_acc + z_acc;
					sticky_tail		= product_sticky || z_sticky;

					if (int_bit_width(result_mantissa) > Traits::accumulator_bits)
					{
						sticky_tail |= int_get_bit(result_mantissa, 0);
						result_mantissa >>= 1;
						++base_exponent;
					}
				}
				else
				{
					int compare = 0;
					if (product_acc > z_acc)
					{
						compare = 1;
					}
					else if (product_acc < z_acc)
					{
						compare = -1;
					}
					else if (product_sticky != z_sticky)
					{
						compare = product_sticky ? 1 : -1;
					}

					if (compare == 0)
					{
						const Sign zero_sign = fenv::get_rounding_mode() == CCM_FE_DOWNWARD ? Sign::NEG : Sign::POS;
						return FPBits::zero(zero_sign).get_val();
					}

					if (compare > 0)
					{
						result_sign = product_sign;
						if (z_sticky)
						{
							result_mantissa = product_acc - z_acc - AccInt{1};
							sticky_tail		= true;
						}
						else
						{
							result_mantissa = product_acc - z_acc;
							sticky_tail		= product_sticky;
						}
					}
					else
					{
						result_sign = z_value.sign;
						if (product_sticky)
						{
							result_mantissa = z_acc - product_acc - AccInt{1};
							sticky_tail		= true;
						}
						else
						{
							result_mantissa = z_acc - product_acc;
							sticky_tail		= z_sticky;
						}
					}

					if (int_is_zero(result_mantissa))
					{
						if (!sticky_tail)
						{
							const Sign zero_sign = fenv::get_rounding_mode() == CCM_FE_DOWNWARD ? Sign::NEG : Sign::POS;
							return FPBits::zero(zero_sign).get_val();
						}

						return wide_fma<T, ShouldSignalExceptions>(x, y, z);
					}

					const int normalize_shift = Traits::accumulator_bits - int_bit_width(result_mantissa);
					result_mantissa <<= static_cast<cpp::size_t>(normalize_shift);
					base_exponent -= normalize_shift;
				}

				return round_normalized<T, AccInt, Traits::accumulator_bits, ShouldSignalExceptions>(result_sign, base_exponent, result_mantissa, sticky_tail);
			}

			// The sticky bit records whether alignment discarded any set bits.
			template <typename T, bool ShouldSignalExceptions>
			[[nodiscard]] constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> wide_fma(T x, T y, T z)
			{
				using FPBits	  = FPBits<T>;
				using StorageType = typename FPBits::storage_type;
				using Sign		  = types::Sign;

				constexpr int IN_EXPLICIT_MANT_LEN	 = static_cast<int>(FPBits::fraction_length) + 1;
				constexpr cpp::size_t PROD_LEN		 = 2U * static_cast<cpp::size_t>(IN_EXPLICIT_MANT_LEN);
				constexpr cpp::size_t TMP_RESULT_LEN = bit_ceil(PROD_LEN + 1U);
				using TmpResultType					 = types::UInt<TMP_RESULT_LEN>;
				using WideFloat						 = types::DyadicFloat<TMP_RESULT_LEN>;

				FPBits x_bits(x);
				FPBits y_bits(y);
				FPBits z_bits(z);

				T special_result{};
				if (special_case_fma<T, ShouldSignalExceptions>(x_bits, y_bits, z_bits, special_result))
				{
					return special_result;
				}

				if (z_bits.is_zero())
				{
					// Round the exact product here so an inexact underflow still reports ERANGE.
					const auto product =
						static_cast<TmpResultType>(x_bits.get_explicit_mantissa()) * static_cast<TmpResultType>(y_bits.get_explicit_mantissa());
					const int exponent = x_bits.get_explicit_exponent() + y_bits.get_explicit_exponent() - 2 * static_cast<int>(FPBits::fraction_length);
					return WideFloat{x_bits.sign() == y_bits.sign() ? Sign::POS : Sign::NEG, exponent, product}
						.template generic_as<T, ShouldSignalExceptions, FPBits, tininess_before<T>>();
				}

				int x_exp = 0;
				int y_exp = 0;
				int z_exp = 0;

				const StorageType implicit_mask = static_cast<StorageType>(FPBits::significand_mask - FPBits::fraction_mask);
				T denormal_scaling =
					FPBits::create_value(Sign::POS, static_cast<StorageType>(static_cast<int>(FPBits::fraction_length) + FPBits::exponent_bias), implicit_mask)
						.get_val();

				if (CCM_UNLIKELY(x_bits.is_subnormal()))
				{
					x_exp -= static_cast<int>(FPBits::fraction_length);
					x *= denormal_scaling;
				}

				if (CCM_UNLIKELY(y_bits.is_subnormal()))
				{
					y_exp -= static_cast<int>(FPBits::fraction_length);
					y *= denormal_scaling;
				}

				if (CCM_UNLIKELY(z_bits.is_subnormal()))
				{
					z_exp -= static_cast<int>(FPBits::fraction_length);
					z *= denormal_scaling;
				}

				x_bits			  = FPBits(x);
				y_bits			  = FPBits(y);
				z_bits			  = FPBits(z);
				const Sign z_sign = z_bits.sign();
				Sign prod_sign	  = x_bits.sign() == y_bits.sign() ? Sign::POS : Sign::NEG;
				x_exp += static_cast<int>(x_bits.get_biased_exponent());
				y_exp += static_cast<int>(y_bits.get_biased_exponent());
				z_exp += static_cast<int>(z_bits.get_biased_exponent());

				const StorageType x_mant = x_bits.get_explicit_mantissa();
				const StorageType y_mant = y_bits.get_explicit_mantissa();
				TmpResultType z_mant	 = TmpResultType(z_bits.get_explicit_mantissa());

				TmpResultType prod_mant = TmpResultType(x_mant) * TmpResultType(y_mant);
				int prod_lsb_exp		= x_exp + y_exp - (FPBits::exponent_bias + (2 * static_cast<int>(FPBits::fraction_length)));

				constexpr int RESULT_MIN_LEN = static_cast<int>(PROD_LEN) - static_cast<int>(FPBits::fraction_length);
				z_mant <<= static_cast<cpp::size_t>(RESULT_MIN_LEN);
				int const z_lsb_exp = z_exp - (static_cast<int>(FPBits::fraction_length) + RESULT_MIN_LEN);
				bool sticky_bits	= false;
				bool z_shifted		= false;

				if (prod_lsb_exp < z_lsb_exp)
				{
					sticky_bits	 = shift_right_with_sticky(z_lsb_exp - prod_lsb_exp, prod_mant);
					prod_lsb_exp = z_lsb_exp;
				}
				else if (z_lsb_exp < prod_lsb_exp)
				{
					z_shifted	= true;
					sticky_bits = shift_right_with_sticky(prod_lsb_exp - z_lsb_exp, z_mant);
				}

				if (prod_sign == z_sign)
				{
					prod_mant += z_mant;
				}
				else
				{
					if (prod_mant >= z_mant)
					{
						if (z_shifted && sticky_bits)
						{
							++z_mant;
						}

						prod_mant -= z_mant;
					}
					else
					{
						if (!z_shifted && sticky_bits)
						{
							++prod_mant;
						}

						prod_mant = z_mant - prod_mant;
						prod_sign = z_sign;
					}
				}

				if (prod_mant == TmpResultType(0))
				{
					prod_sign = fenv::get_rounding_mode() == CCM_FE_DOWNWARD ? Sign::NEG : Sign::POS;
				}

				WideFloat result(prod_sign, prod_lsb_exp - FPBits::exponent_bias, prod_mant);
				if (sticky_bits)
				{
					result.mantissa |= TmpResultType(1);
				}

				return result.template generic_as<T, ShouldSignalExceptions, FPBits, tininess_before<T>>();
			}

			template <bool ShouldSignalExceptions>
			[[nodiscard]] constexpr float software_fmaf(float x, float y, float z)
			{
				// Computing in double and casting to float can round twice.
				return fixed_fma<float, ShouldSignalExceptions>(x, y, z);
			}

#if defined(CCMATH_HAS_SCALAR_SIMD) && !defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY) && defined(CCMATH_HAS_FENV_EXCEPTIONS)

			// Above 2^54 all binary64 midpoints are even so the odd bit preserves the rounding direction. See RuntimeFma.lean.
			[[nodiscard]] CCM_ALWAYS_INLINE double round_scaled(cpp::uint64_t sum, int scale) noexcept
			{
				using Bits			= FPBits<double>;
				using U				= cpp::uint64_t;
				using S				= cpp::int64_t;
				const double factor = Bits(static_cast<U>(scale + Bits::exponent_bias) << 52).get_val();
				volatile S operand	= support::bit_cast<S>(sum);
				return rounding_barrier(static_cast<double>(operand)) * factor;
			}

			[[nodiscard]] CCM_NEVER_INLINE inline bool try_wide_fmaf(float x, float y, float z, float & output) noexcept
			{
				using Bits = FPBits<float>;
				if (!Bits(x).is_normal() || !Bits(y).is_normal() || !Bits(z).is_normal())
				{
					return false;
				}

				const double product		 = static_cast<double>(x) * y;
				const double sum			 = rounding_barrier(product) + static_cast<double>(z);
				constexpr cpp::uint64_t half = cpp::uint64_t{1} << 28;					  // Half a binary32 ULP in binary64.
				constexpr auto lo			 = FPBits<double>(0x1p-126).uintval();		  // Smallest normal binary32.
				constexpr auto hi			 = FPBits<double>(0x1.fffffep+127).uintval(); // Largest finite binary32.
				const auto word				 = FPBits<double>(sum).abs().uintval();
				if (word - lo - 1 >= hi - lo - 1 || (word & (2 * half - 1)) == half)
				{
					return false;
				}

				output = rounding_barrier(static_cast<float>(sum));
				return true;
			}

			[[nodiscard]] CCM_NEVER_INLINE inline bool try_scaled_fma(double x, double y, double z, double & output) noexcept
			{
				using Bits = FPBits<double>;
				using U	   = cpp::uint64_t;

				const Bits a(x), b(y), c(z);
				if (!a.is_normal() || !b.is_normal() || !c.is_normal())
				{
					return false;
				}

				// In units of 2^(exp-104), the product fits in 106 bits and the addend is shifted by 52+gap.
				const int exp	= a.get_exponent() + b.get_exponent();
				const int gap	= c.get_exponent() - exp;
				const int large = gap > 0 ? c.get_exponent() : exp;
				if (static_cast<unsigned>(large + 960) > 1980U)
				{
					return false;
				}

				constexpr U one	   = U{1} << 52;
				const auto product = types::multiword::mul2<U>(a.get_mantissa() | one, b.get_mantissa() | one);
				const U addend	   = c.get_mantissa() | one;
				const U flip	   = U{0} - ((a.uintval() ^ b.uintval()) >> 63);
				const U minus	   = U{0} - (c.uintval() >> 63);
				U sum{};
				int scale{};

				// Keep the low bit odd when we discard nonzero bits so the final conversion rounds correctly.
				if (gap > 20)
				{
					// Only the sticky bit depends on the low word.
					const int cut = gap - 21;
					U p			  = 1;
					if (cut < 42)
					{
						const U high = product[1] >> cut;
						p			 = high | static_cast<U>(product[0] != 0 || (high << cut) != product[1]);
					}

					const U r = addend << 9;
					sum		  = ((p ^ flip) - flip) + ((r ^ minus) - minus);
					scale	  = c.get_exponent() - 61;
				}
				else if (gap < -7)
				{
					// Round a smaller opposite-sign addend away from zero to preserve the floor of the sum.
					U lo{}, hi{};
					bool sticky = false;
					if (gap >= -52)
					{
						const int left = gap + 52;
						lo			   = addend << left;
						hi			   = (addend >> 1) >> (63 - left);
					}
					else if (gap >= -104)
					{
						const int right = -gap - 52;
						lo				= addend >> right;
						sticky			= (lo << right) != addend;
					}
					else
					{
						sticky = true;
					}

					const U invert = flip ^ minus;
					U carry{};
					const U low		  = support::add_with_carry<U>(product[0], lo ^ invert, invert & static_cast<U>(!sticky), carry);
					const U high	  = product[1] + (hi ^ invert) + carry;
					const U magnitude = (high << 20) | (low >> 44) | static_cast<U>(sticky || ((low << 20) != 0));
					sum				  = (magnitude ^ flip) - flip;
					scale			  = exp - 60;
				}
				else
				{
					// Leave enough room for the signed sum to fit in 63 magnitude bits.
					const int shift	  = gap > 1 ? 43 + gap : 44;
					const int shift_z = 52 + gap - shift;
					const U reduced	  = (product[1] << (64 - shift)) | (product[0] >> shift);
					const U p		  = reduced | static_cast<U>((product[0] << (64 - shift)) != 0);
					const U r		  = addend << shift_z;
					sum				  = ((p ^ flip) - flip) + ((r ^ minus) - minus);
					scale			  = exp + shift - 104;
					if (sum + (U{1} << 54) < (U{1} << 55))
					{
						return false;
					}
				}

				output = round_scaled(sum, scale);
				return true;
			}

			[[nodiscard]] CCM_ALWAYS_INLINE bool try_normal_fmaf(float x, float y, float z, float & output) noexcept
			{
				if (CCM_UNLIKELY((!regular_exponents<32>(x, y, z))))
				{
					return try_wide_fmaf(x, y, z, output);
				}

				// The product is exact in binary64 so we only need to check for double rounding at binary32 midpoints.
				const double product			= static_cast<double>(x) * y;
				const double sum				= rounding_barrier(product) + static_cast<double>(z);
				constexpr cpp::uint64_t halfway = cpp::uint64_t{1} << 28;
				if (CCM_UNLIKELY((FPBits<double>(sum).uintval() & (2 * halfway - 1)) == halfway))
				{
					return false;
				}

				output = rounding_barrier(static_cast<float>(sum));
				return true;
			}

			[[nodiscard]] CCM_ALWAYS_INLINE bool try_normal_fma(double x, double y, double z, double & output) noexcept
			{
				using Bits = FPBits<double>;
				using U	   = cpp::uint64_t;

				const Bits a(x), b(y), c(z);
				const int exp = a.get_exponent() + b.get_exponent();
				const int gap = c.get_exponent() - exp;
				if (CCM_UNLIKELY((!regular_exponents<512>(x, y, z) || static_cast<unsigned>(gap + 7) > 17U)))
				{
					return try_scaled_fma(x, y, z, output);
				}

				// Prescale both factors so the high word gives the truncated significand.
				constexpr U one	   = U{1} << 52;
				const int offset   = gap > 1 ? gap - 1 : 0;
				const U ax		   = (a.uintval() << 11) | (U{1} << 63);
				const U by		   = (b.get_mantissa() | one) << (9 - offset);
				const auto product = types::multiword::mul2<U>(ax, by);
				const U p		   = product[1] | static_cast<U>(product[0] != 0);
				const U r		   = (c.get_mantissa() | one) << (8 + gap - offset);
				const U flip	   = U{0} - ((a.uintval() ^ b.uintval()) >> 63);
				const U minus	   = U{0} - (c.uintval() >> 63);
				const U sum		   = ((p ^ flip) - flip) + ((r ^ minus) - minus);

				// Cancellation can put a midpoint on the odd grid so we need the full product.
				if (CCM_UNLIKELY(sum + (U{1} << 54) < (U{1} << 55)))
				{
					return false;
				}

				const int scale = exp + offset - 60;
				output			= round_scaled(sum, scale);
				return true;
			}
#endif
		} // namespace fma_internal

		// Quiet FMA adapted from LLVM libc/src/__support/FPUtil/generic/FMA.h.
		template <typename T>
		[[nodiscard]] constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> generic_fma(T x, T y, T z)
		{
			if constexpr (cpp::is_same_v<T, float>)
			{
				return fma_internal::software_fmaf</*ShouldSignalExceptions=*/false>(x, y, z);
			}
			else if constexpr (get_fp_type<T>() == FPType::eBinary64)
			{
				return fma_internal::fixed_fma<double, /*ShouldSignalExceptions=*/false>(
					static_cast<double>(x), static_cast<double>(y), static_cast<double>(z));
			}
			else
			{
				return fma_internal::wide_fma<T, /*ShouldSignalExceptions=*/false>(x, y, z);
			}
		}

		template <typename T>
		[[nodiscard]] CCM_NEVER_INLINE constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> public_fma(T x, T y, T z)
		{
			if constexpr (cpp::is_same_v<T, float>)
			{
				return fma_internal::software_fmaf</*ShouldSignalExceptions=*/true>(x, y, z);
			}
			else if constexpr (get_fp_type<T>() == FPType::eBinary64)
			{
				return fma_internal::fixed_fma<double, /*ShouldSignalExceptions=*/true>(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z));
			}
			else
			{
				return fma_internal::wide_fma<T, /*ShouldSignalExceptions=*/true>(x, y, z);
			}
		}

		template <typename T>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> dispatch_fma(T x, T y, T z)
		{
			if (!rt::use_native_math())
			{
				return public_fma(x, y, z);
			}

			if constexpr (rt::has_native_fma<T>)
			{
				// Keep nonzero residuals normal even with DAZ or FTZ enabled.
				constexpr unsigned radius = cpp::numeric_limits<T>::digits == 24 ? 32U : 128U;
				if (CCM_LIKELY(regular_exponents<radius>(x, y, z)))
				{
					return round_in_current_mode<rt::ScalarMath<T>::fmadd>(rt::scalar_input(x), rt::scalar_input(y), rt::scalar_input(z));
				}
#if defined(CCMATH_HAS_SCALAR_SSE2)
				if (CCM_UNLIKELY((_mm_getcsr() & 0x8040U) != 0))
				{
					return public_fma(x, y, z);
				}

				if constexpr ((fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) == 0)
				{
					// Hardware FMA can raise invalid before we check the result.
					if (CCM_UNLIKELY(!FPBits<T>(x).is_finite() || !FPBits<T>(y).is_finite() || !FPBits<T>(z).is_finite()))
					{
						return public_fma(x, y, z);
					}
				}

				const T fused = round_in_current_mode<rt::ScalarMath<T>::fmadd>(rt::scalar_input(x), rt::scalar_input(y), rt::scalar_input(z));

				constexpr bool reports_errno = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrno)) != 0;
				const auto magnitude		 = FPBits<T>(fused).abs().uintval();
				if (CCM_UNLIKELY(magnitude >= FPBits<T>::max_normal().uintval() || (reports_errno && magnitude <= FPBits<T>::min_normal().uintval())))
				{
					return public_fma(x, y, z);
				}

				return fused;
#else
				return public_fma(x, y, z);
#endif
			}
			else
			{
#ifdef CCMATH_RUNTIME_FMA
				if constexpr (rt::ScalarMath<T>::available && (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0)
				{
					if (fma_internal::can_use_hardware_fma(x, y, z))
					{
						return round_in_current_mode<rt::ScalarMath<T>::fmadd>(rt::scalar_input(x), rt::scalar_input(y), rt::scalar_input(z));
					}
				}
#endif
#if defined(CCMATH_HAS_SCALAR_SIMD) && !defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY) && defined(CCMATH_HAS_FENV_EXCEPTIONS)
				if constexpr (cpp::is_same_v<T, float> && !has_excess_precision<float>)
				{
					float result{};
					if (CCM_LIKELY(fma_internal::try_normal_fmaf(x, y, z, result)))
					{
						return result;
					}
				}
				else if constexpr (get_fp_type<T>() == FPType::eBinary64 && !has_excess_precision<double>)
				{
					double result{};
					if (CCM_LIKELY(fma_internal::try_normal_fma(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z), result)))
					{
						return static_cast<T>(result);
					}
				}
#endif
				return public_fma(x, y, z);
			}
		}
	} // namespace support::fp

CCM_END_INTERNAL_NAMESPACE

/// \endcond
