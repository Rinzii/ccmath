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

#include "../../config/abi.hpp"
#include "../../config/arch/check_scalar_support.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../predef/attributes/pure.hpp"
#include "../../predef/likely.hpp"
#include "../../types/int128_types.hpp"
#include "../../types/sign.hpp"
#include "../always_false.hpp"
#include "../bits.hpp"
#include "../math_support.hpp"
#if defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCMATH_COMPILER_MSVC)
	#include "../is_constant_evaluated.hpp"

	#include <emmintrin.h>
#endif
#include "../type_traits.hpp"

#if __SIZEOF_LONG_DOUBLE__ == 12
	#include "../../types/big_int.hpp"
#endif

#include <cassert>
#include <cfloat>
#include <climits>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		/// All supported floating point types
		enum class FPType : cpp::uint8_t
		{
			eBinary32,
			eBinary64,
			eBinary80,
			eBinary128,
		};

		namespace internal
		{
			template <FPType>
			struct FPLayout
			{};

			template <>
			struct FPLayout<FPType::eBinary32>
			{
				using storage_type									  = cpp::uint32_t;
				static constexpr cpp::int_fast32_t sign_length		  = 1;
				static constexpr cpp::int_fast32_t exponent_length	  = 8;
				static constexpr cpp::int_fast32_t significand_length = 23;
				static constexpr cpp::int_fast32_t fraction_length	  = significand_length;
			};

			template <>
			struct FPLayout<FPType::eBinary64>
			{
				using storage_type									  = cpp::uint64_t;
				static constexpr cpp::int_fast32_t sign_length		  = 1;
				static constexpr cpp::int_fast32_t exponent_length	  = 11;
				static constexpr cpp::int_fast32_t significand_length = 52;
				static constexpr cpp::int_fast32_t fraction_length	  = significand_length;
			};

			template <>
			struct FPLayout<FPType::eBinary80>
			{
				// Special case for 96-bit long double on x86
#if __SIZEOF_LONG_DOUBLE__ == 12
				using storage_type = types::UInt<__SIZEOF_LONG_DOUBLE__ * CHAR_BIT>;
#else
				using storage_type = types::uint128_t;
#endif
				static constexpr cpp::int_fast32_t sign_length		  = 1;
				static constexpr cpp::int_fast32_t exponent_length	  = 15;
				static constexpr cpp::int_fast32_t significand_length = 64;
				static constexpr cpp::int_fast32_t fraction_length	  = significand_length - 1;
			};

			template <>
			struct FPLayout<FPType::eBinary128>
			{
				using storage_type									  = types::uint128_t;
				static constexpr cpp::int_fast32_t sign_length		  = 1;
				static constexpr cpp::int_fast32_t exponent_length	  = 15;
				static constexpr cpp::int_fast32_t significand_length = 112;
				static constexpr cpp::int_fast32_t fraction_length	  = significand_length;
			};

			template <FPType fp_type>
			struct FPStorage
			{
				using Layout	   = FPLayout<fp_type>;
				using storage_type = typename Layout::storage_type;

				static constexpr auto sign_length		 = Layout::sign_length;
				static constexpr auto exponent_length	 = Layout::exponent_length;
				static constexpr auto significand_length = Layout::significand_length;
				static constexpr auto fraction_length	 = Layout::fraction_length;

				static constexpr int total_length = sign_length + exponent_length + significand_length;

				static constexpr int storage_length = sizeof(storage_type) * CHAR_BIT;
				static_assert(storage_length >= total_length,
							  "ccmath - FPBits: Some how the storage is not able to hold the entire floating point number. This should never happen!");

				static constexpr cpp::int32_t exponent_bias = (1U << (exponent_length - 1U)) - 1U;
				static_assert(exponent_bias > 0, "ccmath - FPBits: The exponent bias should always be positive. This should never happen!");

				static constexpr storage_type significand_mask = mask_trailing_ones<storage_type, significand_length>();

				static constexpr storage_type exponent_mask = mask_trailing_ones<storage_type, exponent_length>() << significand_length;

				static constexpr storage_type sign_mask = mask_trailing_ones<storage_type, sign_length>() << (exponent_length + significand_length);

				static constexpr storage_type exponent_significand_mask = mask_trailing_ones<storage_type, exponent_length + significand_length>();

				static constexpr storage_type fp_bits_mask = mask_trailing_ones<storage_type, total_length>();

				static constexpr storage_type fraction_mask = mask_trailing_ones<storage_type, fraction_length>();

				static_assert((significand_mask & exponent_mask) == 0 && ((significand_mask | exponent_mask) & sign_mask) == 0,
							  "Bitmasks overlap! significand_mask, exponent_mask, and sign_mask must be disjoint");
				static_assert((significand_mask | exponent_mask | sign_mask) == fp_bits_mask, "Bitmasks do not fully cover the floating-point mask");

			protected:
				static constexpr storage_type quiet_bit_mask = static_cast<storage_type>(1) << (fraction_length - 1);

				static constexpr storage_type merge(storage_type a, storage_type b, storage_type mask)
				{
					// Public domain masked merge from https://graphics.stanford.edu/~seander/bithacks.html#MaskedMerge
					return a ^ ((a ^ b) & mask);
				}

				template <typename T>
				struct TypedInt // NOLINT(cppcoreguidelines-special-member-functions)
				{
					using value_type = T;

					constexpr explicit TypedInt(T value) : value(value) {}

					constexpr TypedInt(const TypedInt & value)			   = default;
					constexpr TypedInt & operator=(const TypedInt & value) = default;

					constexpr explicit operator T() const
					{
						return value;
					}

					[[nodiscard]] constexpr storage_type to_storage_type() const
					{
						return storage_type(value);
					}

					friend constexpr bool operator==(TypedInt a, TypedInt b)
					{
						return a.value == b.value;
					}

					friend constexpr bool operator!=(TypedInt a, TypedInt b)
					{
						return a.value != b.value;
					}

				protected:
					T value;
				};

				struct Exponent : TypedInt<cpp::int32_t>
				{
					using BASE = TypedInt<cpp::int32_t>;
					using BASE::BASE;

					static constexpr Exponent subnormal()
					{
						return Exponent(-exponent_bias);
					}

					static constexpr Exponent min()
					{
						return Exponent(1 - exponent_bias);
					}

					static constexpr Exponent zero()
					{
						return Exponent(0);
					}

					static constexpr Exponent max()
					{
						return Exponent(exponent_bias);
					}

					static constexpr Exponent inf()
					{
						return Exponent(exponent_bias + 1);
					}
				};

				struct BiasedExponent : TypedInt<cpp::uint32_t>
				{
					using BASE = TypedInt<cpp::uint32_t>;
					using BASE::BASE;

					// NOLINTNEXTLINE(google-explicit-constructor) - This constructor CANNOT be explicit.
					constexpr BiasedExponent(Exponent exp) : BASE(static_cast<cpp::uint32_t>(static_cast<cpp::int32_t>(exp) + exponent_bias)) {}

					// NOLINTNEXTLINE(google-explicit-constructor)
					constexpr operator Exponent() const
					{
						return Exponent(static_cast<cpp::int32_t>(BASE::value) - exponent_bias);
					}

					constexpr BiasedExponent & operator++()
					{
						assert(*this != BiasedExponent(Exponent::inf())); // Legal in C++14 and above
						++BASE::value;
						return *this;
					}

					constexpr BiasedExponent & operator--()
					{
						assert(*this != BiasedExponent(Exponent::subnormal())); // Legal in C++14 and above
						--BASE::value;
						return *this;
					}
				};

				struct Significand : TypedInt<storage_type>
				{
					using BASE = TypedInt<storage_type>;
					using BASE::BASE;

					friend constexpr Significand operator|(const Significand a, const Significand b)
					{
						return Significand(storage_type(a.to_storage_type() | b.to_storage_type()));
					}

					friend constexpr Significand operator^(const Significand a, const Significand b)
					{
						return Significand(storage_type(a.to_storage_type() ^ b.to_storage_type()));
					}

					friend constexpr Significand operator>>(const Significand a, int shift)
					{
						return Significand(storage_type(a.to_storage_type() >> shift));
					}

					static constexpr Significand zero()
					{
						return Significand(storage_type(0));
					}

					static constexpr Significand lsb()
					{
						return Significand(storage_type(1));
					}

					static constexpr Significand msb()
					{
						return Significand(storage_type(1) << (significand_length - 1));
					}

					static constexpr Significand bits_all_ones()
					{
						return Significand(significand_mask);
					}
				};

				static constexpr storage_type encode(BiasedExponent exp)
				{
					return (exp.to_storage_type() << significand_length) & exponent_mask;
				}

				static constexpr storage_type encode(Significand value)
				{
					return value.to_storage_type() & significand_mask;
				}

				static constexpr storage_type encode(BiasedExponent exp, Significand sig)
				{
					return encode(exp) | encode(sig);
				}

				static constexpr storage_type encode(types::Sign sign, storage_type magnitude)
				{
					return sign.is_neg() ? sign_mask | magnitude : magnitude;
				}

				static constexpr Significand leading_bit	  = fp_type == FPType::eBinary80 ? Significand::msb() : Significand::zero();
				static constexpr storage_type one_bits		  = encode(Exponent::zero(), leading_bit);
				static constexpr storage_type min_normal_bits = encode(Exponent::min(), leading_bit);
				static constexpr storage_type max_normal_bits = encode(Exponent::max(), Significand::bits_all_ones());
				static constexpr storage_type inf_bits		  = encode(Exponent::inf(), leading_bit);

				constexpr FPStorage() : bits(0) {}

				// NOLINTNEXTLINE(google-explicit-constructor)
				constexpr FPStorage(storage_type value) : bits(value) {}

				/// Observer Functions

				[[nodiscard]] CCM_ATTR_PURE constexpr storage_type exp_sig_bits() const
				{
					return bits & exponent_significand_mask;
				}

				/// Parts of the floating point number

				storage_type bits{};

			public:
				[[nodiscard]] CCM_ATTR_PURE constexpr types::Sign sign() const
				{
					return (bits & sign_mask) ? types::Sign::NEG : types::Sign::POS;
				}

				constexpr void set_sign(types::Sign signVal)
				{
					if (static_cast<bool>(bits & sign_mask) != signVal.is_neg())
					{
						bits ^= sign_mask;
					}
				}

			protected:
				/// Observer Functions

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_zero() const
				{
					return (bits & exponent_significand_mask) == 0;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_nan() const
				{
					return (bits & exponent_significand_mask) > exponent_mask;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_quiet_nan() const
				{
					return (bits & exponent_significand_mask) >= (inf_bits | quiet_bit_mask);
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_inf() const
				{
					return (bits & exponent_significand_mask) == inf_bits;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_finite() const
				{
					return (bits & exponent_mask) != exponent_mask;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_subnormal() const
				{
					return (bits & exponent_mask) == 0;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_normal() const
				{
					const auto exp = bits & exponent_mask;
					return exp != 0 && exp != exponent_mask;
				}

				CCM_ATTR_PURE constexpr storage_type get_explicit_mantissa() const
				{
					const auto fraction = bits & fraction_mask;
					return (bits & exponent_mask) == 0 ? fraction : fraction | (static_cast<storage_type>(1) << significand_length);
				}
			};

			struct FPStorage80 : FPStorage<FPType::eBinary80>
			{
				using BASE = FPStorage;
				using BASE::fraction_length;
				using BASE::fraction_mask;
				using BASE::storage_type;

				static constexpr storage_type EXPLICIT_BIT_MASK = static_cast<storage_type>(1) << fraction_length;

				/// The X80 significand includes an explicit bit and the fractional part.
				static_assert((EXPLICIT_BIT_MASK & fraction_mask) == 0, "Explicit bit and fractional part must not overlap.");
				static_assert((EXPLICIT_BIT_MASK | fraction_mask) == significand_mask, "Explicit bit and fractional part must cover the entire significand.");

			protected:
				using BASE::BASE;

			public:
				/// Observer Functions

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_nan() const
				{
					const auto exp = bits & exponent_mask;
					if (exp == exponent_mask)
					{
						return !is_inf();
					}

					return exp != 0 && !get_implicit_bit();
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_finite() const
				{
					const auto exp = bits & exponent_mask;
					return exp != exponent_mask && (exp == 0 || get_implicit_bit());
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_normal() const
				{
					const auto exp = bits & exponent_mask;
					return exp != 0 && exp != exponent_mask && get_implicit_bit();
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr storage_type get_explicit_mantissa() const
				{
					return bits & significand_mask;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool get_implicit_bit() const
				{
					return static_cast<bool>(bits & EXPLICIT_BIT_MASK);
				}

				constexpr void set_implicit_bit(bool implicitVal)
				{
					if (get_implicit_bit() != implicitVal)
					{
						bits ^= EXPLICIT_BIT_MASK;
					}
				}
			};

			template <FPType fp_type>
			using FPRepSem = cpp::conditional_t<fp_type == FPType::eBinary80, FPStorage80, FPStorage<fp_type>>;

			template <FPType fp_type, typename RetT>
			struct FPRepImpl : FPRepSem<fp_type>
			{
				using BASE		   = FPRepSem<fp_type>;
				using storage_type = typename BASE::storage_type;

			protected:
				using BASE::bits;
				using BASE::encode;
				using BASE::exp_sig_bits;
				using BASE::fp_bits_mask;

			public:
				/// Constants

				using BASE::exponent_bias;
				using BASE::exponent_mask;
				using BASE::fraction_mask;
				using BASE::sign_mask;
				using BASE::significand_length;
				using BASE::significand_mask;
				static constexpr int max_biased_exponent = (1 << BASE::exponent_length) - 1;

				/// Constructors

				constexpr FPRepImpl() = default;

				constexpr explicit FPRepImpl(storage_type x) : BASE(x) {}

				/// Comparison Operators

				constexpr friend bool operator==(FPRepImpl a, FPRepImpl b)
				{
					return a.uintval() == b.uintval();
				}

				constexpr friend bool operator!=(FPRepImpl a, FPRepImpl b)
				{
					return a.uintval() != b.uintval();
				}

				// Representation
				CCM_ATTR_PURE constexpr storage_type uintval() const
				{
					return bits & fp_bits_mask;
				}

				constexpr void set_uintval(storage_type value)
				{
					bits = (value & fp_bits_mask);
				}

				/// Builder  Functions

				static constexpr RetT zero(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, 0)};
				}

				static constexpr RetT one(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, BASE::one_bits)};
				}

				static constexpr RetT min_subnormal(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, 1)};
				}

				static constexpr RetT max_subnormal(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, fraction_mask)};
				}

				static constexpr RetT min_normal(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, BASE::min_normal_bits)};
				}

				static constexpr RetT max_normal(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, BASE::max_normal_bits)};
				}

				static constexpr RetT inf(types::Sign sign = types::Sign::POS)
				{
					return RetT{encode(sign, BASE::inf_bits)};
				}

				static constexpr RetT signaling_nan(types::Sign sign = types::Sign::POS, storage_type v = 0)
				{
					// NOLINTNEXTLINE(readability-implicit-bool-conversion) - MSVC needs the implicit conversion.
					return RetT{encode(sign, BASE::inf_bits | (v ? v & fraction_mask : BASE::quiet_bit_mask >> 1))};
				}

				static constexpr RetT quiet_nan(types::Sign sign = types::Sign::POS, storage_type v = 0)
				{
					return RetT{encode(sign, BASE::inf_bits | BASE::quiet_bit_mask | (v & fraction_mask))};
				}

				/// Modifier Functions

				constexpr RetT abs() const
				{
					return RetT(bits & BASE::exponent_significand_mask);
				}

				/// Observer Functions

				using BASE::get_explicit_mantissa;
				using BASE::is_finite;
				using BASE::is_inf;
				using BASE::is_nan;
				using BASE::is_normal;
				using BASE::is_quiet_nan;
				using BASE::is_subnormal;
				using BASE::is_zero;
				using BASE::sign;

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_signaling_nan() const
				{
					return is_nan() && !is_quiet_nan();
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr storage_type magnitude_rank() const
				{
					if constexpr (fp_type == FPType::eBinary80)
					{
						storage_type exponent = get_biased_exponent();
						if (exponent == 0 && BASE::get_implicit_bit())
						{
							exponent = 1;
						}

						return (exponent << BASE::fraction_length) | get_mantissa();
					}
					else
					{
						return exp_sig_bits();
					}
				}

				[[nodiscard]] static constexpr RetT from_magnitude_rank(types::Sign sign, storage_type rank)
				{
					if constexpr (fp_type == FPType::eBinary80)
					{
						const storage_type exponent	   = rank >> BASE::fraction_length;
						const storage_type integer_bit = exponent == 0 ? 0 : BASE::EXPLICIT_BIT_MASK;
						return create_value(sign, exponent, integer_bit | (rank & fraction_mask));
					}
					else
					{
						return RetT{encode(sign, rank)};
					}
				}

				constexpr RetT step_magnitude(bool away_from_zero) const
				{
					if constexpr (fp_type == FPType::eBinary80)
					{
						const storage_type magnitude = magnitude_rank();
						return from_magnitude_rank(sign(), away_from_zero ? magnitude + 1U : magnitude - 1U);
					}
					else
					{
						return RetT(away_from_zero ? bits + 1U : bits - 1U);
					}
				}

				constexpr RetT next_toward_inf() const
				{
					return is_finite() ? step_magnitude(true) : RetT(bits);
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_inf_or_nan() const
				{
					return !is_finite();
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_neg() const
				{
					return static_cast<bool>(bits & sign_mask);
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr bool is_pos() const
				{
					return (bits & sign_mask) == 0;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr cpp::uint16_t get_biased_exponent() const
				{
					return static_cast<cpp::uint16_t>((bits & exponent_mask) >> significand_length);
				}

				constexpr void set_biased_exponent(storage_type biased)
				{
					bits = BASE::merge(bits, biased << significand_length, exponent_mask);
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr int get_exponent() const
				{
					return static_cast<int>(get_biased_exponent()) - exponent_bias;
				}

				[[nodiscard]] CCM_ATTR_PURE constexpr int get_explicit_exponent() const
				{
					const int biased = get_biased_exponent();
					if (biased == 0)
					{
						return is_zero() ? 0 : 1 - exponent_bias;
					}

					return biased - exponent_bias;
				}

				CCM_ATTR_PURE constexpr storage_type get_mantissa() const
				{
					return bits & fraction_mask;
				}

				constexpr void set_mantissa(storage_type mantVal)
				{
					bits = BASE::merge(bits, mantVal, fraction_mask);
				}

				constexpr void set_significand(storage_type sigVal)
				{
					bits = BASE::merge(bits, sigVal, significand_mask);
				}

				// For Binary80 Extended Precision, implicit bit needs to be set correctly in the 'mantissa' by the caller.
				static constexpr RetT create_value(types::Sign sign, storage_type biased_exp, storage_type mantissa)
				{
					const auto magnitude = ((biased_exp << significand_length) & exponent_mask) | (mantissa & significand_mask);
					return RetT{encode(sign, magnitude)};
				}

				// TODO(IanP): Review whether make_value and FPRep should remain or move into ld80-specific code.
				static constexpr RetT make_value(storage_type number, int expo)
				{
					// Result = number * 2^(expo + 1 - exponent_bias)
					FPRepImpl result(0);
					int lz = BASE::fraction_length + 1 - (BASE::storage_length - countl_zero(number));

					number <<= lz;
					expo -= lz;

					if (CCM_LIKELY(expo >= 0))
					{
						// Mask will remove implicit number bit
						result.set_significand(number);
						result.set_biased_exponent(expo + 1);
					}
					else
					{
						result.set_significand(number >> -expo);
					}

					return RetT(result.uintval());
				}
			};

			template <FPType fp_type>
			// TODO(IanP): Review whether FPRep is still needed or should fold into FPRepImpl.
			struct FPRep : FPRepImpl<fp_type, FPRep<fp_type>>
			{
				using BASE		   = FPRepImpl<fp_type, FPRep<fp_type>>;
				using storage_type = typename BASE::storage_type;
				using BASE::BASE;

				constexpr explicit operator storage_type() const
				{
					return BASE::uintval();
				}
			};

		} // namespace internal

		template <typename T>
		constexpr FPType get_fp_type()
		{
			using UnqualT = cpp::remove_cv_t<T>;
			if constexpr (cpp::is_same_v<UnqualT, float> && FLT_MANT_DIG == 24)
			{
				return FPType::eBinary32;
			}
			else if constexpr (cpp::is_same_v<UnqualT, double> && DBL_MANT_DIG == 53)
			{
				return FPType::eBinary64;
			}
			else if constexpr (cpp::is_same_v<UnqualT, long double>)
			{
				if constexpr (LDBL_MANT_DIG == 53)
				{
					return FPType::eBinary64;
				} // long double is the same as double
				else if constexpr (LDBL_MANT_DIG == 64)
				{
					return FPType::eBinary80;
				} // long double is 80-bits
				else if constexpr (LDBL_MANT_DIG == 113)
				{
					return FPType::eBinary128;
				} // long double is 128-bits
			}
			else
			{
				static_assert(always_false<UnqualT>, "Unsupported type");
			}

			return FPType::eBinary32; // This will never be reached due to assert. Only here to appease the compiler.
		}

		template <typename T>
		struct FPBits final : internal::FPRepImpl<get_fp_type<T>(), FPBits<T>>
		{
			static_assert(traits::ccm_is_floating_point_v<T>, "FPBits instantiated with invalid type.");
			using BASE		   = internal::FPRepImpl<get_fp_type<T>(), FPBits<T>>;
			using storage_type = typename BASE::storage_type;

			constexpr FPBits() = default;

			constexpr explicit FPBits(T x) : BASE(bit_cast<storage_type>(x)) {}

			constexpr explicit FPBits(storage_type x) : BASE(x) {}

			// Prevent accidental type promotion or conversion form being able to happen. Exact types only.
			template <typename XType>
			constexpr explicit FPBits(XType) = delete;

			// A value-only sign mask avoids constructing two FPBits objects during constant evaluation.
			[[nodiscard]] static constexpr T abs_value(T x)
			{

#if defined(CCMATH_HAS_SCALAR_SSE2) && defined(CCMATH_COMPILER_MSVC)
				// Otherwise MSVC on Win32 can split each double into two words on the stack.
				if constexpr (get_fp_type<T>() == FPType::eBinary64)
				{
					if (!is_constant_evaluated())
					{
						return static_cast<T>(_mm_cvtsd_f64(_mm_andnot_pd(_mm_set_sd(-0.0), _mm_set_sd(static_cast<double>(x)))));
					}
				}
#endif
				return bit_cast<T>(bit_cast<storage_type>(x) & BASE::exponent_significand_mask);
			}

			constexpr T get_val() const
			{
				return bit_cast<T>(BASE::bits);
			}
		};
	} // namespace support::fp

CCM_END_INTERNAL_NAMESPACE

/// \endcond
