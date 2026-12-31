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
#include "../../../__internal/config/type_support.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/predef/likely.hpp"
#include "../../../__internal/predef/simd_vectorize.hpp"
#include "../../../__internal/support/bit_cast.hpp"
#include "../../../__internal/support/bits.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fenv/rounding_mode.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/sign.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		namespace internal
		{
			template <typename T>
			struct Is80BitLongDouble
			{
				static constexpr bool value = false;
			};

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
			template <>
			struct Is80BitLongDouble<long double>
			{
				static constexpr bool value = true;
			};
#endif

			template <typename T>
			constexpr bool Is80BitLongDouble_v = Is80BitLongDouble<T>::value;

			template <typename T>
			constexpr void normalize(int & exponent, typename support::fp::FPBits<T>::storage_type & mantissa)
			{
				const int shift = support::countl_zero(mantissa) - ((8 * static_cast<int>(sizeof(mantissa))) - 1 - support::fp::FPBits<T>::fraction_length);
				exponent -= shift;
				mantissa <<= shift;
			}

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT64
			template <>
			constexpr void normalize<long double>(int & exponent, cpp::uint64_t & mantissa)
			{
				normalize<double>(exponent, mantissa);
			}
#elif defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80)
			template <>
			constexpr void normalize<long double>(int & exponent, support::fp::FPBits<long double>::storage_type & mantissa)
			{
				const auto shift = static_cast<unsigned int>(static_cast<unsigned long>(support::countl_zero(static_cast<cpp::uint64_t>(mantissa))) -
															 (8 * sizeof(cpp::uint64_t) - 1 - support::fp::FPBits<long double>::fraction_length));
				exponent -= shift; // NOLINT(cppcoreguidelines-narrowing-conversions, bugprone-narrowing-conversions)
				mantissa <<= shift;
			}
#endif

			namespace impl
			{
				template <typename UInt>
				[[nodiscard]] constexpr UInt integer_sqrt(UInt value, UInt root) noexcept
				{
					for (auto next = (root + value / root) / 2; next < root; next = (root + value / root) / 2)
					{
						root = next;
					}

					return root;
				}

				namespace bit80
				{
					// ReSharper disable once CppFunctionIsNotImplemented
					constexpr long double sqrt_calc_80bits(long double x);

#ifdef CCM_TYPES_LONG_DOUBLE_IS_FLOAT80
					constexpr long double sqrt_calc_80bits(long double x)
					{
						using Bits				   = support::fp::FPBits<long double>;
						using storage_type		   = Bits::storage_type;
						constexpr storage_type one = static_cast<storage_type>(1) << Bits::fraction_length;

						const Bits bits(x);

						if (bits == Bits::inf(types::Sign::POS) || bits.is_zero() || bits.is_nan())
						{
							return x;
						}

						constexpr auto nan_type = Bits::quiet_nan().get_val();
						if (bits.is_neg())
						{
							return nan_type;
						}

						int x_exp			= bits.get_explicit_exponent();
						storage_type x_mant = bits.get_mantissa();

						// If we have denormal values, normalize it.
						if (bits.get_implicit_bit())
						{
							x_mant |= one;
						}
						else if (bits.is_subnormal())
						{
							normalize<long double>(x_exp, x_mant);
						}

						// Ensure that the exponent is even.
						if ((x_exp & 1) != 0)
						{
							--x_exp;
							x_mant <<= 1;
						}

						storage_type y = one;
						storage_type r = x_mant - one;

						CCM_IF_CONSTEVAL
						{
	#ifdef CCM_TYPES_HAS_INT128
							const auto radicand = x_mant << Bits::fraction_length;
							y					= integer_sqrt(radicand, one << 1);
							r					= radicand - y * y;
	#else
							for (storage_type current_bit = one >> 1; current_bit != 0U; current_bit >>= 1)
							{
								r <<= 1;
								if (const storage_type tmp = (y << 1) + current_bit; r >= tmp)
								{
									r -= tmp;
									y += current_bit;
								}
							}
	#endif
						}
						else // If we are not in a constant evaluated context, we can vectorize the loop.
						{
							CCM_SIMD_VECTORIZE for (storage_type current_bit = one >> 1; current_bit != 0U; current_bit >>= 1)
							{
								r <<= 1;
								if (const storage_type tmp = (y << 1) + current_bit; r >= tmp)
								{
									r -= tmp;
									y += current_bit;
								}
							}
						}

						if (!support::is_constant_evaluated() && r != 0)
						{
							support::fenv::raise_inexact_if_required();
						}

						// We perform one more iteration to ensure that the result is correctly rounded.
						bool round_bit{false};
						r <<= 2;
						if (const storage_type tmp = (y << 2) + 1; r >= tmp)
						{
							r -= tmp;
							round_bit = true;
						}

						// Append the exponent field.
						x_exp = ((x_exp >> 1) + Bits::exponent_bias);
						y |= (static_cast<storage_type>(x_exp) << (Bits::fraction_length + 1));

						const auto lsb = static_cast<bool>(y & 1); // Least significant bit

						switch (support::fenv::get_rounding_mode())
						{
						case CCM_FE_TONEAREST:
							// Round to nearest, ties to even
							if (round_bit && (lsb || (r != 0)))
							{
								++y;
							}

							break;
						case CCM_FE_UPWARD:
							if (round_bit || (r != 0))
							{
								++y;
							}

							break;
						default: break;
						}

						// Rounding can carry into the exponent.
						support::fp::FPBits<long double> out(0.0L);
						out.set_biased_exponent(y >> (Bits::fraction_length + 1));
						out.set_implicit_bit(true);
						out.set_mantissa(y & (one - 1));

						return out.get_val();
					}
#endif
				} // namespace bit80

				struct ReciprocalSqrtCoefficients
				{
					cpp::uint16_t intercept;
					cpp::uint16_t slope;
				};

				// Sollya fpminimax(1/sqrt(x + 1/(2*unit)), 1, [|15, 16|], interval, fixed, relative), refined in generate_sqrt_table.sollya.
				inline constexpr ReciprocalSqrtCoefficients RSQRT_COEFFS[96] = {
					{0xbe8bU, 0x7d19U}, {0xbbaeU, 0x778bU}, {0xb8ebU, 0x7258U}, {0xb64cU, 0x6d8dU}, {0xb3c8U, 0x6914U}, {0xb161U, 0x64ecU}, {0xaf13U, 0x610aU},
					{0xacd2U, 0x5d57U}, {0xaaa7U, 0x59dfU}, {0xa899U, 0x56aaU}, {0xa69dU, 0x53a4U}, {0xa4b0U, 0x50c6U}, {0xa2d5U, 0x4e13U}, {0xa105U, 0x4b7fU},
					{0x9f4bU, 0x4918U}, {0x9d8eU, 0x46baU}, {0x9bffU, 0x44a6U}, {0x9a5dU, 0x4284U}, {0x98d4U, 0x408dU}, {0x9757U, 0x3eafU}, {0x95e7U, 0x3ceaU},
					{0x9488U, 0x3b42U}, {0x9319U, 0x398fU}, {0x91c8U, 0x3807U}, {0x907fU, 0x368fU}, {0x8f39U, 0x3521U}, {0x8e04U, 0x33ccU}, {0x8cd2U, 0x3280U},
					{0x8ba7U, 0x3141U}, {0x8a75U, 0x3000U}, {0x895aU, 0x2edcU}, {0x8870U, 0x2deeU}, {0x8718U, 0x2c96U}, {0x862fU, 0x2bb1U}, {0x8529U, 0x2ab3U},
					{0x8435U, 0x29caU}, {0x8336U, 0x28daU}, {0x824cU, 0x2801U}, {0x8157U, 0x2721U}, {0x806eU, 0x264fU}, {0x7f8dU, 0x2587U}, {0x7eb2U, 0x24c7U},
					{0x7dd4U, 0x2407U}, {0x7d01U, 0x2353U}, {0x7c30U, 0x22a3U}, {0x7b66U, 0x21fbU}, {0x7a9dU, 0x2156U}, {0x79c5U, 0x20a7U}, {0x791bU, 0x201fU},
					{0x784eU, 0x1f7dU}, {0x779cU, 0x1ef2U}, {0x76e0U, 0x1e61U}, {0x7623U, 0x1dd1U}, {0x757dU, 0x1d54U}, {0x74cdU, 0x1cd1U}, {0x741bU, 0x1c4eU},
					{0x7376U, 0x1bd6U}, {0x72bdU, 0x1b51U}, {0x722cU, 0x1aeaU}, {0x7187U, 0x1a76U}, {0x70f3U, 0x1a0fU}, {0x7059U, 0x19a5U}, {0x6fb6U, 0x1936U},
					{0x6f23U, 0x18d3U}, {0x6e90U, 0x1871U}, {0x6e00U, 0x1812U}, {0x6d6dU, 0x17b2U}, {0x6ce8U, 0x175cU}, {0x6c5dU, 0x1703U}, {0x6bcfU, 0x16a9U},
					{0x6b56U, 0x165dU}, {0x6ac2U, 0x1601U}, {0x6a40U, 0x15b1U}, {0x69c0U, 0x1563U}, {0x693dU, 0x1514U}, {0x68b4U, 0x14c2U}, {0x6837U, 0x1478U},
					{0x67cfU, 0x143bU}, {0x6749U, 0x13edU}, {0x66ccU, 0x13a5U}, {0x6678U, 0x1375U}, {0x65e9U, 0x1324U}, {0x6587U, 0x12edU}, {0x650bU, 0x12a8U},
					{0x6497U, 0x1268U}, {0x6436U, 0x1233U}, {0x63cdU, 0x11faU}, {0x6356U, 0x11baU}, {0x62edU, 0x1182U}, {0x6285U, 0x114bU}, {0x621eU, 0x1115U},
					{0x61bcU, 0x10e2U}, {0x615fU, 0x10b2U}, {0x60e2U, 0x1072U}, {0x60a1U, 0x1051U}, {0x6026U, 0x1013U},
				};

				template <int FractionBits>
				[[nodiscard]] constexpr cpp::uint64_t rounded_sqrt_ct(cpp::uint64_t mantissa) noexcept
				{
					const auto radicand = mantissa << (60 - FractionBits);
					cpp::uint64_t root	= 0x1'2000'0000ULL - 0xd200'0000'0000'0000ULL / ((radicand >> 31) + 0xd000'0000ULL);
					root				= (root + radicand / root) >> 1;

					if constexpr (FractionBits == 23)
					{
						root = (root + radicand / root) >> 8;
					}
					else
					{
						root = (root - 2 + radicand / root) >> 1;
						root = (root << 22) + (((radicand - root * root) << 21) / root);
					}

					if constexpr (support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST)
					{
						return root + ((root * (root + 1) - (mantissa << FractionBits)) >> 63);
					}
					else if constexpr (support::fenv::constant_eval_rounding_mode() == CCM_FE_UPWARD)
					{
						return root + ((root * root - (mantissa << FractionBits)) >> 63);
					}
					else
					{
						return root - (((mantissa << FractionBits) - root * root) >> 63);
					}
				}

				template <int FractionBits>
				[[nodiscard]] constexpr cpp::uint64_t normalized_sqrt(cpp::uint64_t mantissa) noexcept
				{
					// A Q16 input selects a Q32 reciprocal estimate while the product retains 30 fraction bits.
					const auto scaled  = FractionBits == 23 ? mantissa << 7 : mantissa >> 22;
					const auto & coeff = RSQRT_COEFFS[(scaled >> 25) - 32];
					const auto inverse = (cpp::uint64_t{coeff.intercept} << 17) - coeff.slope * (scaled >> 14);
					const auto product = (scaled * inverse) >> 32;

					// Bias the Newton factor down so the Q30 root never exceeds the exact root.
					const auto factor  = (cpp::uint64_t{3} << 30) - 1 - ((product * inverse) >> 32);
					const auto refined = product * factor;

					cpp::uint64_t root{};
					if constexpr (FractionBits == 23)
					{
						root = (refined + (cpp::uint64_t{1} << 37)) >> 38;
					}
					else
					{
						// Multiply the exact Q60 remainder by the refined Q29 reciprocal to recover the low 22 bits.
						const auto high		  = refined >> 31;
						const auto reciprocal = (inverse * factor) >> 34;
						const auto remainder  = (mantissa << 8) - high * high;
						root				  = (high << 22) + ((remainder * reciprocal + (cpp::uint64_t{1} << 37)) >> 38);
					}

					// The estimate is the floor or one higher, so only an overshoot sets bit 63 of the modular residual.
					const auto residual = (mantissa << FractionBits) - root * root;
					return root - (residual >> 63);
				}

				template <typename T>
				CCM_ALWAYS_INLINE constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> sqrt_calc_bits(const support::fp::FPBits<T> & bits)
				{
					using FPBits_t			   = support::fp::FPBits<T>;
					using storage_type		   = typename FPBits_t::storage_type;
					constexpr storage_type one = static_cast<storage_type>(1) << FPBits_t::fraction_length;

					int x_exp			= bits.get_exponent();
					storage_type x_mant = bits.get_mantissa();

					if (CCM_LIKELY(bits.uintval() >= FPBits_t::min_normal().uintval() && bits.uintval() < FPBits_t::inf().uintval()))
					{
						x_mant |= one;
					}
					else if (!bits.is_neg() && bits.is_subnormal() && !bits.is_zero())
					{
						++x_exp;
						normalize<T>(x_exp, x_mant);
					}
					// Preserve signed zeros and NaN payloads before rejecting negative inputs.
					else if (bits.is_zero() || bits.is_nan() || bits == FPBits_t::inf())
					{
						return bits.get_val();
					}
					else
					{
						return -FPBits_t::quiet_nan().get_val();
					}

					// Ensure that the exponent is even.
					if (x_exp & 1)
					{
						--x_exp;
						x_mant <<= 1;
					}

					storage_type y = one;
					storage_type r = x_mant - one;

					// Rounding needs the floor of the root and its exact remainder.
					if constexpr (FPBits_t::fraction_length == 23 || FPBits_t::fraction_length == 52)
					{
						constexpr int fraction_bits = FPBits_t::fraction_length;
						const auto root				= normalized_sqrt<fraction_bits>(x_mant);
						y							= static_cast<storage_type>(root);
						r							= static_cast<storage_type>((static_cast<cpp::uint64_t>(x_mant) << fraction_bits) - root * root);
					}
					else
					{
						for (storage_type current_bit = one >> 1; current_bit; current_bit >>= 1)
						{
							r <<= 1;
							const storage_type tmp = (y << 1) + current_bit; // 2*y(n - 1) + 2^(-n-1)
							if (r >= tmp)
							{
								r -= tmp;
								y += current_bit;
							}
						}
					}

					if (!support::is_constant_evaluated() && r != 0)
					{
						support::fenv::raise_inexact_if_required();
					}

					// Keep mode non-const to avoid trial constant evaluation.
					if (int mode = support::fenv::get_rounding_mode(); CCM_LIKELY(mode == CCM_FE_TONEAREST))
					{
						// The squared midpoint adds y + 1/4, which an integer remainder cannot equal.
						if (r > y)
						{
							++y;
						}
					}
					else if (r != 0 && mode == CCM_FE_UPWARD)
					{
						++y;
					}

					// The leading significand bit supplies one unit of the biased exponent.
					const auto exponent = static_cast<storage_type>((x_exp >> 1) + FPBits_t::exponent_bias - 1);
					y += exponent << FPBits_t::fraction_length;

					return support::bit_cast<T>(y);
				}

				template <typename T>
				CCM_ALWAYS_INLINE constexpr cpp::enable_if_t<cpp::is_floating_point_v<T>, T> sqrt_impl(T x) // NOLINT
				{
					// The x87 format stores its leading significand bit explicitly.
					if constexpr (Is80BitLongDouble_v<T>)
					{
						return bit80::sqrt_calc_80bits(x);
					}
					else
					{
						return sqrt_calc_bits<T>(support::fp::FPBits<T>{x});
					}
				}
			} // namespace impl
		} // namespace internal

		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		CCM_ALWAYS_INLINE constexpr T sqrt_gen(T num)
		{
			using Bits = support::fp::FPBits<T>;
			using UInt = typename Bits::storage_type;

			if constexpr (Bits::fraction_length == 23 || Bits::fraction_length == 52)
			{
				CCM_IF_CONSTEVAL
				{
					enum : UInt
					{
						fraction_bits = Bits::fraction_length,
						fraction_mask = Bits::fraction_mask,
						exponent_mask = Bits::exponent_mask,
						exponent_bias = Bits::exponent_bias,
						one			  = fraction_mask + 1
					};

					const auto bits = builtin::bit_cast_ct<UInt>(num);
					if (bits != 0 && bits < exponent_mask)
					{
						int exponent  = static_cast<int>((bits >> fraction_bits) + (exponent_bias - 2));
						UInt mantissa = (bits & fraction_mask) | one;
						if (bits < one)
						{
							++exponent;
							mantissa = bits;
							internal::normalize<T>(exponent, mantissa);
						}

						return builtin::bit_cast_ct<T>((static_cast<UInt>(exponent >> 1) << fraction_bits) +
													   static_cast<UInt>(internal::impl::rounded_sqrt_ct<fraction_bits>(mantissa << (exponent & 1))));
					}
				}
			}

			return support::fp::deterministic_result(internal::impl::sqrt_impl(num), num);
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
