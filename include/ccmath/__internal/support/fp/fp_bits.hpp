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

#include "ccmath/__internal/predef/likely.hpp"
#include "ccmath/__internal/support/always_false.hpp"
#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/__internal/support/math_support.hpp"
#include "ccmath/__internal/support/type_traits.hpp"
#include "ccmath/__internal/types/int128_types.hpp"
#include "ccmath/__internal/types/sign.hpp"

#include <cfloat>
#include <climits>
#include <cstdint>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp
{

	/// All supported floating point types
	enum class FPType : std::uint8_t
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
			using storage_type									  = std::uint32_t;
			static constexpr std::int_fast32_t sign_length		  = 1;
			static constexpr std::int_fast32_t exponent_length	  = 8;
			static constexpr std::int_fast32_t significand_length = 23;
			static constexpr std::int_fast32_t fraction_length	  = significand_length;
		};

		template <>
		struct FPLayout<FPType::eBinary64>
		{
			using storage_type									  = std::uint64_t;
			static constexpr std::int_fast32_t sign_length		  = 1;
			static constexpr std::int_fast32_t exponent_length	  = 11;
			static constexpr std::int_fast32_t significand_length = 52;
			static constexpr std::int_fast32_t fraction_length	  = significand_length;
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
			static constexpr std::int_fast32_t sign_length		  = 1;
			static constexpr std::int_fast32_t exponent_length	  = 15;
			static constexpr std::int_fast32_t significand_length = 64;
			static constexpr std::int_fast32_t fraction_length	  = significand_length - 1;
		};

		template <>
		struct FPLayout<FPType::eBinary128>
		{
			using storage_type									  = types::uint128_t;
			static constexpr std::int_fast32_t sign_length		  = 1;
			static constexpr std::int_fast32_t exponent_length	  = 15;
			static constexpr std::int_fast32_t significand_length = 112;
			static constexpr std::int_fast32_t fraction_length	  = significand_length;
		};

		template <FPType fp_type>
		struct FPStorage : FPLayout<fp_type>
		{
			using BASE = FPLayout<fp_type>;

			using BASE::exponent_length;

			using BASE::significand_length;

			using BASE::sign_length;

			static constexpr int total_length = sign_length + exponent_length + significand_length;

			using BASE::fraction_length;

			using storage_type = typename BASE::storage_type;

			static constexpr int storage_length = sizeof(storage_type) * CHAR_BIT;
			static_assert(storage_length >= total_length,
						  "ccmath - FPBits: Some how the storage is not able to hold the entire floating point number. This should never happen!");

			static constexpr std::int32_t exponent_bias = (1U << (exponent_length - 1U)) - 1U;
			static_assert(exponent_bias > 0, "ccmath - FPBits: The exponent bias should always be positive. This should never happen!");

			static constexpr storage_type significand_mask = mask_trailing_ones<storage_type, significand_length>();

			static constexpr storage_type exponent_mask = mask_trailing_ones<storage_type, exponent_length>() << significand_length;

			static constexpr storage_type sign_mask = mask_trailing_ones<storage_type, sign_length>() << (exponent_length + significand_length);

			static constexpr storage_type exponent_significand_mask = mask_trailing_ones<storage_type, exponent_length + significand_length>();

			static constexpr storage_type fp_bits_mask = mask_trailing_ones<storage_type, total_length>();

			static constexpr storage_type fraction_mask = mask_trailing_ones<storage_type, fraction_length>();

			static_assert((significand_mask & exponent_mask & sign_mask) == 0,
						  "Bitmasks overlap! significand_mask, exponent_mask, and sign_mask must be disjoint");
			static_assert((significand_mask | exponent_mask | sign_mask) == fp_bits_mask, "Bitmasks do not fully cover the floating-point mask");

		protected:
			static constexpr storage_type merge(storage_type a, storage_type b, storage_type mask)
			{
				// Algorithm taken from here. All algorithms from here are public domain.
				// https://graphics.stanford.edu/~seander/bithacks.html#MaskedMerge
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

			struct Exponent : TypedInt<std::int32_t>
			{
				using BASE = TypedInt<std::int32_t>;
				using BASE::BASE;

				static constexpr auto subnormal()
				{
					return Exponent(-exponent_bias);
				}

				static constexpr auto min()
				{
					return Exponent(1 - exponent_bias);
				}

				static constexpr auto zero()
				{
					return Exponent(0);
				}

				static constexpr auto max()
				{
					return Exponent(exponent_bias);
				}

				static constexpr auto inf()
				{
					return Exponent(exponent_bias + 1);
				}
			};

			struct BiasedExponent : TypedInt<std::uint32_t>
			{
				using BASE = TypedInt<std::uint32_t>;
				using BASE::BASE;

				// NOLINTNEXTLINE(google-explicit-constructor) - This constructor CANNOT be explicit.
				constexpr BiasedExponent(Exponent exp) : BASE(static_cast<std::uint32_t>(static_cast<std::int32_t>(exp) + exponent_bias)) {}

				// NOLINTNEXTLINE(google-explicit-constructor)
				constexpr operator Exponent() const
				{
					return Exponent(static_cast<std::int32_t>(BASE::value) - exponent_bias);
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

				static constexpr auto zero()
				{
					return Significand(storage_type(0));
				}

				static constexpr auto lsb()
				{
					return Significand(storage_type(1));
				}

				static constexpr auto msb()
				{
					return Significand(storage_type(1) << (significand_length - 1));
				}

				static constexpr auto bits_all_ones()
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

			static constexpr storage_type encode(types::Sign sign, BiasedExponent exp, Significand sig)
			{
				if (sign.is_neg())
				{
					return sign_mask | encode(exp, sig);
				}

				return encode(exp, sig);
			}

			constexpr FPStorage() : bits(0) {}

			// NOLINTNEXTLINE(google-explicit-constructor)
			constexpr FPStorage(storage_type value) : bits(value) {}

			/// Observer Functions

			[[nodiscard]] constexpr storage_type exp_bits() const
			{
				return bits & exponent_mask;
			}

			[[nodiscard]] constexpr storage_type sig_bits() const
			{
				return bits & significand_mask;
			}

			[[nodiscard]] constexpr storage_type exp_sig_bits() const
			{
				return bits & exponent_significand_mask;
			}

			/// Parts of the floating point number

			[[nodiscard]] constexpr BiasedExponent biased_exponent() const
			{
				return BiasedExponent(static_cast<std::uint32_t>(exp_bits() >> significand_length));
			}

			constexpr void set_biased_exponent(BiasedExponent biased)
			{
				bits = merge(bits, encode(biased), exponent_mask);
			}

			storage_type bits{};

		public:
			[[nodiscard]] constexpr types::Sign sign() const
			{
				return (bits & sign_mask) ? types::Sign::NEG : types::Sign::POS;
			}

			constexpr void set_sign(types::Sign signVal)
			{
				if (sign() != signVal)
				{
					bits ^= sign_mask;
				}
			}
		};

		template <FPType fp_type, typename RetT>
		struct FPRepSem : FPStorage<fp_type>
		{
			using BASE = FPStorage<fp_type>;
			using BASE::fraction_length;
			using BASE::fraction_mask;
			using typename BASE::storage_type;

		protected:
			using BASE::BASE;
			using BASE::bits;
			using BASE::encode;
			using BASE::exp_bits;
			using BASE::exp_sig_bits;
			using BASE::sig_bits;
			using typename BASE::Exponent;
			using typename BASE::Significand;

		public:
			/// Builder Functions

			static constexpr RetT zero(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::subnormal(), Significand::zero()));
			}

			static constexpr RetT one(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::zero(), Significand::zero()));
			}

			static constexpr RetT min_subnormal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::subnormal(), Significand::lsb()));
			}

			static constexpr RetT max_subnormal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::subnormal(), Significand::bits_all_ones()));
			}

			static constexpr RetT min_normal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::min(), Significand::zero()));
			}

			static constexpr RetT max_normal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::max(), Significand::bits_all_ones()));
			}

			static constexpr RetT inf(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::inf(), Significand::zero()));
			}

			static constexpr RetT signaling_nan(types::Sign sign = types::Sign::POS, storage_type v = 0)
			{
				return RetT(encode(sign, Exponent::inf(), (v ? Significand(v) : (Significand::msb() >> 1))));
			}

			static constexpr RetT quiet_nan(types::Sign sign = types::Sign::POS, storage_type v = 0)
			{
				return RetT(encode(sign, Exponent::inf(), Significand::msb() | Significand(v)));
			}

			/// Observer Functions

			[[nodiscard]] constexpr bool is_zero() const
			{
				return exp_sig_bits() == 0;
			}

			[[nodiscard]] constexpr bool is_nan() const
			{
				return exp_sig_bits() > encode(Exponent::inf(), Significand::zero());
			}

			[[nodiscard]] constexpr bool is_quiet_nan() const
			{
				return exp_sig_bits() >= encode(Exponent::inf(), Significand::msb());
			}

			[[nodiscard]] constexpr bool is_signaling_nan() const
			{
				return is_nan() && !is_quiet_nan();
			}

			[[nodiscard]] constexpr bool is_inf() const
			{
				return exp_sig_bits() == encode(Exponent::inf(), Significand::zero());
			}

			[[nodiscard]] constexpr bool is_finite() const
			{
				return exp_bits() != encode(Exponent::inf());
			}

			[[nodiscard]] constexpr bool is_subnormal() const
			{
				return exp_bits() == encode(Exponent::subnormal());
			}

			[[nodiscard]] constexpr bool is_normal() const
			{
				return is_finite() && !is_subnormal();
			}

			constexpr storage_type get_explicit_mantissa() const
			{
				if (is_subnormal())
				{
					return sig_bits();
				}

				return (storage_type(1) << BASE::significand_length) | sig_bits();
			}
		};

		template <typename RetT>
		struct FPRepSem<FPType::eBinary80, RetT> : FPStorage<FPType::eBinary80>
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
			using BASE::encode;
			using BASE::Exponent;
			using BASE::Significand;

		public:
			/// Builder Functions

			static constexpr RetT zero(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::subnormal(), Significand::zero()));
			}

			static constexpr RetT one(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::zero(), Significand::msb()));
			}

			static constexpr RetT min_subnormal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::subnormal(), Significand::lsb()));
			}

			static constexpr RetT max_subnormal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::subnormal(), Significand::bits_all_ones() ^ Significand::msb()));
			}

			static constexpr RetT min_normal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::min(), Significand::msb()));
			}

			static constexpr RetT max_normal(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::max(), Significand::bits_all_ones()));
			}

			static constexpr RetT inf(types::Sign sign = types::Sign::POS)
			{
				return RetT(encode(sign, Exponent::inf(), Significand::msb()));
			}

			static constexpr RetT signaling_nan(types::Sign sign = types::Sign::POS, storage_type v = 0)
			{
				// NOLINTNEXTLINE(readability-implicit-bool-conversion) - We want v to implicitly convert to bool as if we don't sometimes MSVC breaks.
				return RetT(encode(sign, Exponent::inf(), Significand::msb() | (v ? Significand(v) : (Significand::msb() >> 2))));
			}

			static constexpr RetT quiet_nan(types::Sign sign = types::Sign::POS, storage_type v = 0)
			{
				return RetT(encode(sign, Exponent::inf(), Significand::msb() | (Significand::msb() >> 1) | Significand(v)));
			}

			/// Observer Functions

			[[nodiscard]] constexpr bool is_zero() const
			{
				return exp_sig_bits() == 0;
			}

			[[nodiscard]] constexpr bool is_nan() const
			{
				if (exp_bits() == encode(Exponent::inf()))
				{
					return !is_inf();
				}

				if (exp_bits() != encode(Exponent::subnormal()))
				{
					return (sig_bits() & encode(Significand::msb())) == 0;
				}

				return false;
			}

			[[nodiscard]] constexpr bool is_quiet_nan() const
			{
				return exp_sig_bits() >= encode(Exponent::inf(), Significand::msb() | (Significand::msb() >> 1));
			}

			[[nodiscard]] constexpr bool is_signaling_nan() const
			{
				return is_nan() && !is_quiet_nan();
			}

			[[nodiscard]] constexpr bool is_inf() const
			{
				return exp_sig_bits() == encode(Exponent::inf(), Significand::msb());
			}

			[[nodiscard]] constexpr bool is_finite() const
			{
				return !is_inf() && !is_nan();
			}

			[[nodiscard]] constexpr bool is_subnormal() const
			{
				return exp_bits() == encode(Exponent::subnormal());
			}

			[[nodiscard]] constexpr bool is_normal() const
			{
				if (const auto exp = exp_bits(); exp == encode(Exponent::subnormal()) || exp == encode(Exponent::inf()))
				{
					return false;
				}

				return get_implicit_bit();
			}

			[[nodiscard]] constexpr storage_type get_explicit_mantissa() const
			{
				return sig_bits();
			}

			[[nodiscard]] constexpr bool get_implicit_bit() const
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

		template <FPType fp_type, typename RetT>
		struct FPRepImpl : FPRepSem<fp_type, RetT>
		{
			using BASE		   = FPRepSem<fp_type, RetT>;
			using storage_type = typename BASE::storage_type;

		protected:
			using BASE::bits;
			using BASE::encode;
			using BASE::exp_bits;
			using BASE::exp_sig_bits;

			using typename BASE::BiasedExponent;
			using typename BASE::Exponent;
			using typename BASE::Significand;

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
			constexpr storage_type uintval() const
			{
				return bits & fp_bits_mask;
			}

			constexpr void set_uintval(storage_type value)
			{
				bits = (value & fp_bits_mask);
			}

			/// Builder  Functions

			using BASE::inf;
			using BASE::max_normal;
			using BASE::max_subnormal;
			using BASE::min_normal;
			using BASE::min_subnormal;
			using BASE::one;
			using BASE::quiet_nan;
			using BASE::signaling_nan;
			using BASE::zero;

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
			using BASE::is_signaling_nan;
			using BASE::is_subnormal;
			using BASE::is_zero;
			using BASE::sign;

			[[nodiscard]] constexpr storage_type magnitude_rank() const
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

			constexpr RetT step_magnitude(bool away_from_zero) const
			{
				if constexpr (fp_type == FPType::eBinary80)
				{
					const storage_type magnitude	 = magnitude_rank();
					const storage_type next			 = away_from_zero ? magnitude + 1U : magnitude - 1U;
					const storage_type next_exponent = next >> BASE::fraction_length;
					const storage_type integer_bit	 = next_exponent == 0 ? 0 : BASE::EXPLICIT_BIT_MASK;
					return create_value(sign(), next_exponent, integer_bit | (next & fraction_mask));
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

			[[nodiscard]] constexpr bool is_inf_or_nan() const
			{
				return !is_finite();
			}

			[[nodiscard]] constexpr bool is_neg() const
			{
				return sign().is_neg();
			}

			[[nodiscard]] constexpr bool is_pos() const
			{
				return sign().is_pos();
			}

			[[nodiscard]] constexpr std::uint16_t get_biased_exponent() const
			{
				return static_cast<std::uint16_t>(static_cast<std::uint32_t>(BASE::biased_exponent()));
			}

			constexpr void set_biased_exponent(storage_type biased)
			{
				BASE::set_biased_exponent(BiasedExponent(static_cast<std::uint32_t>(static_cast<std::int32_t>(biased))));
			}

			[[nodiscard]] constexpr int get_exponent() const
			{
				return static_cast<std::int32_t>(Exponent(BASE::biased_exponent()));
			}

			[[nodiscard]] constexpr int get_explicit_exponent() const
			{
				Exponent exponent(BASE::biased_exponent());
				if (is_zero())
				{
					exponent = Exponent::zero();
				}

				if (exponent == Exponent::subnormal())
				{
					exponent = Exponent::min();
				}

				return static_cast<std::int32_t>(exponent);
			}

			constexpr storage_type get_mantissa() const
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
				return RetT(encode(sign, BiasedExponent(static_cast<std::uint32_t>(biased_exp)), Significand(mantissa)));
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
	static constexpr FPType get_fp_type()
	{
		using UnqualT = std::remove_cv_t<T>;
		if constexpr (std::is_same_v<UnqualT, float> && FLT_MANT_DIG == 24)
		{
			return FPType::eBinary32;
		}
		else if constexpr (std::is_same_v<UnqualT, double> && DBL_MANT_DIG == 53)
		{
			return FPType::eBinary64;
		}
		else if constexpr (std::is_same_v<UnqualT, long double>)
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

		template <typename XType>
		constexpr explicit FPBits(XType x)
		{
			using UnQual = typename std::remove_cv_t<XType>;
			if constexpr (std::is_same_v<UnQual, T>)
			{
				BASE::bits = bit_cast<storage_type>(x);
			}
			else if constexpr (std::is_same_v<UnQual, storage_type>)
			{
				BASE::bits = x;
			}
			else
			{
				// Prevent accidental type promotion or conversion form being able to happen. Exact types only.
				static_assert(always_false<XType>);
			}
		}

		constexpr T get_val() const
		{
			return bit_cast<T>(BASE::bits);
		}
	};

} // namespace ccm::_internal::support::fp

/// \endcond
