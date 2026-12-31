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
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"

// Payne-Hanek reduction uses pi/32 for sine and cosine or pi/2 for tangent.

#include "../../config/type_support.hpp"
#include "../../predef/attributes/never_inline.hpp"
#include "../../support/bits.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/narrow_eval.hpp"
#include "../../support/math_support.hpp"
#include "../../types/big_int.hpp"
#include "../../types/int128_types.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl::sincos_ph
	{
		// Base 2^64 digits of 8/pi from MPFR, padded on the left for small exponents.
		inline constexpr cpp::uint64_t EIGHT_OVER_PI[] = {
			0ULL,
			2ULL,
			0x8be60db9391054a7ULL,
			0xf09d5f47d4d37703ULL,
			0x6d8a5664f10e4107ULL,
			0xf9458eaf7aef1586ULL,
			0xdc91b8e909374b80ULL,
			0x1924bba827464873ULL,
			0xf877ac72c4a69cfbULL,
			0xa208d7d4baed1213ULL,
			0xa671c09ad17df904ULL,
			0xe64758e60d4ce7d2ULL,
			0x72117e2ef7e4a0ecULL,
			0x7fe25fff7816603fULL,
			0xbcbc462d6829b47dULL,
			0xb4d9fb3c9f2c26ddULL,
			0x3d18fd9a797fa8b5ULL,
			0xd49eeb1faf97c5ecULL,
			0xf41ce7de294a4ba9ULL,
			0xafed7ec47e357421ULL,
			0x580cc11bf1edaeafULL,
			0xc33ef0826bd0d876ULL,
			0xa78e45857b986c21ULL,
			0x9666157c5281a102ULL,
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT80) || defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT128)
			0x37ff620135cc9cc4ULL,
			0x1818555b29cea325ULL,
			0x8389ef0231ad1f10ULL,
			0x670d9f3773a024aaULL,
			0x0d6711da2e58729bULL,
			0x76bd13455c6414faULL,
			0x97fc1c14fdf8cfa0ULL,
			0xcb0b793e60c9f6efULL,
			0x0cf49bbdac797be2ULL,
			0x7ce87cd72bc9fc76ULL,
			0x1fc48641f1f091abULL,
			0xe9bb55dcb4c10cecULL,
			0x571852d674670f0bULL,
			0x12b50534b1740031ULL,
			0x19f618b5c78e6b1aULL,
			0x6c0188cdf34ad25eULL,
			0x9ed35554dfd8fb5cULL,
			0x60428ff1d934aa75ULL,
			0x92af5dc3e1f18d5eULL,
			0xc1eb9c545d592703ULL,
			0x6758ece2129f2c8cULL,
			0x91de2b588d516ae4ULL,
			0x7c006c2bc77f3867ULL,
			0xfcc67da87999855eULL,
			0x651feeb361fdfaddULL,
			0x948a27a0c982ff9bULL,
			0x3713bc24d9b350fdULL,
			0x775f785b78ed624aULL,
			0x6f78a08b4ba218a1ULL,
			0x356388cb2b185b8cULL,
			0x232df78143005e9cULL,
			0x77cd6f8060d04cb9ULL,
			0x884a0c05220d6e3bULL,
			0xd5fec2b7cba4790dULL,
			0x29234d9c436376a9ULL,
			0x097ebb3985aa90a0ULL,
			0x2ad2674fca9819fdULL,
			0xdd720f0a8e20f185ULL,
			0xe1ce296a32bef75dULL,
			0xbd8e98b72effd3beULL,
			0x06359f0499172954ULL,
			0xdb672b4aa0a23587ULL,
			0x09df24485098126dULL,
			0x184b116711131722ULL,
			0x46c937cc5c02b50fULL,
			0x539524a44357f7f2ULL,
			0xf80332507bbb39c3ULL,
			0xd4f84e03c7b30f9eULL,
			0xcca3e31e50164cf9ULL,
			0xc706cc24bbcd142eULL,
			0x704a21ec82ae7ed4ULL,
			0xbb0a491cbcc9edb5ULL,
			0x5432429dc87f9daeULL,
			0x5b2cc52859e789e5ULL,
			0x06277fd25e53a213ULL,
			0x9b8a5cc665afb620ULL,
			0xd97d7c3bf6eed269ULL,
			0x21b2919d09c9c4c9ULL,
			0x7636e0567c2796f0ULL,
			0x94c634e5d3dc7014ULL,
			0xc0043035a0212d63ULL,
			0xb8b242a91c0b9dd0ULL,
			0x935af699f7ddc921ULL,
			0xbbbc5a7e9a523bdaULL,
			0x46d1454f47c82b3cULL,
			0xce6081f92fd5a18eULL,
			0xc97cfb740d7501feULL,
			0x2614a549570190dcULL,
			0x4361b4c920c9d531ULL,
			0x6f51c539b9511704ULL,
			0x242da7d4ab559852ULL,
			0x741c9d4011776ceeULL,
			0xd315dba85fe61df5ULL,
			0xad26e89c74a5a65aULL,
			0xb333195052b5ab8aULL,
			0x4227662141c8b2faULL,
			0x9012501dddc0c3ccULL,
			0x9ff002a1c7a92709ULL,
			0x98f781920f765e5cULL,
			0xfe8ff6510e321837ULL,
			0x7904c674e64a31c3ULL,
			0x779edc5cef7c20acULL,
			0xdc568201724e016aULL,
			0x48444363a03ebe01ULL,
			0xb12fff6c3e40e1d8ULL,
			0x616456958aef2d86ULL,
			0xe6271ef5004013cbULL,
			0x489dd527dadbaeecULL,
			0x8b6ea85028bc9a25ULL,
			0xda0d90ccec246a50ULL,
			0x3aa8e9470a8c76bbULL,
			0xb6bc4899713709b6ULL,
			0x71e8b65d5b020cfcULL,
			0x0fdbc0263100ae64ULL,
			0xc5b41ed0e4548031ULL,
			0x6f0f63124bd52eb7ULL,
			0x1a97293b34de9cdaULL,
			0xa79a524aada10b77ULL,
			0x798c67be31d94a2dULL,
			0xa0df6ff2ae86b8c4ULL,
			0x577e86b8036bec31ULL,
			0x993592dc17b4c194ULL,
			0xa6fd595cebfd1ee7ULL,
			0xe5abcef9d77e4ca0ULL,
			0xc202afda3198572cULL,
			0x10188be877936692ULL,
			0xccf63c6d5c2734dbULL,
			0xa5093a92f84ed48cULL,
			0xcc6aabc2a1953e97ULL,
			0x07483cfc2f35e16dULL,
			0xdbe48c122dedc85eULL,
			0x254e9b1b89b9bc03ULL,
			0xafbd612a6edf6b12ULL,
			0xe99aab3f3dd8740bULL,
			0x44b7c6c7066631deULL,
			0xb70f69221a8177dfULL,
			0xd20318bfc2b26bb3ULL,
			0x76f170fdb77b407fULL,
			0x1e42db6ca8e8968eULL,
			0x6abc024d4eb4115eULL,
			0xdad0b4a5fa012e9cULL,
			0x1f683aa9da8565ecULL,
			0xa84858b6df73f797ULL,
			0xebfb6e27f6fa25b1ULL,
			0xdb93f2a419c200f8ULL,
			0x55ba17fe1ff41cf8ULL,
			0xa0cd9d861860abaaULL,
			0xf536bf9ecdb9b63cULL,
			0xe59e556efcc5235eULL,
			0x105b7cc10cb71cd5ULL,
			0x849739c326e32cc3ULL,
			0xf5b2fe88029391b0ULL,
			0x168375691dbc8748ULL,
			0x498a1172e52585c3ULL,
			0x8159ac054a64dd55ULL,
			0x42df547b13c4cd7dULL,
			0xb84f90c176a4ba17ULL,
			0x0ec874d8ca8692dcULL,
			0x2352c7a887dc5b91ULL,
			0xa63ddffc9e000c30ULL,
			0xb5023683353e6694ULL,
			0x834e8acc2974bd0bULL,
			0xe6d32f684742f9f7ULL,
			0x076e6ef45eae068bULL,
			0x2971a8205d54b954ULL,
			0x009fc051fe181f85ULL,
			0x902c5235065b7afaULL,
			0x1cabf76ad895acd2ULL,
			0x25effbcc167afee5ULL,
			0x3da9a2a0a9296b11ULL,
			0x3ef3e0b6616b5e57ULL,
			0x1fd235343698e881ULL,
			0x7d5e92c4fc5254e2ULL,
			0x000483321b75c6dbULL,
			0x7b27d582fc459535ULL,
			0xac1c06b2c2334302ULL,
			0xc92155443bec7b0dULL,
			0xca54ec1a8cd50301ULL,
			0xef701b311783e8a5ULL,
			0x3b232b5907cfa379ULL,
			0x91f361926cc6fb67ULL,
			0x0e5e935161df178dULL,
			0xa44f6bc0f0eae918ULL,
			0x61197dd557d6f74bULL,
			0x1a49b974bab3b510ULL,
			0x3908f8721f1187a7ULL,
			0xf4a7cf5b9f29f088ULL,
			0xd645bf178022375fULL,
			0xff89a9bb1bf6c304ULL,
			0x224dd175f2cab5aeULL,
			0x75bb35edc8f9a847ULL,
			0x1aa73fdf7dcca6ebULL,
			0x26d54402dc36cb88ULL,
			0x92e9d181f7962b61ULL,
			0xd0b0543430620651ULL,
			0x99f858a405d9ea7eULL,
			0xfbf7f7bd1558d9fbULL,
			0x644f67b2e6ea2ff2ULL,
			0x5f109ea0c70dbbc4ULL,
			0xdb16515aa362d6a2ULL,
			0xd03b333cb62448d1ULL,
			0x5dbe2558b38f3a66ULL,
			0xe4835aa979ae70a8ULL,
			0xfb317c45282ff7efULL,
			0xd385b4ee38b21b8aULL,
			0x1353a6a6d3f347bbULL,
			0xbf24d4b984e4bd10ULL,
			0x84e323646c2bf205ULL,
			0xa92bef6070be12d1ULL,
			0x4e32653b30895371ULL,
			0x54ab5b1b0258642eULL,
			0xe1c0699255a58168ULL,
			0x9bb948fc3c45fc46ULL,
			0xd7d3d72ff0b6f0d3ULL,
			0xbaf0d33177a1817bULL,
			0x766e399fbcce4ae0ULL,
			0x5f266d6186f15f87ULL,
			0x1a0d4440fb6121c7ULL,
			0x777470b68462bd18ULL,
			0xb0875fcd6661eb67ULL,
			0x01527bea193ff019ULL,
			0x5ab9e794d88a248aULL,
			0xb4e3724d9eaba154ULL,
			0xe09a0a6f9f2a9035ULL,
			0x46c4ce643b5ea520ULL,
			0x15a7c2c9969e21feULL,
			0x5d3220db47e6ce48ULL,
			0x852a09ec873e6372ULL,
			0x7d01551f70e9d385ULL,
			0x0bad9f7e77f97f51ULL,
			0x7a919dedeab2ea8bULL,
			0xd9548e20ad56e904ULL,
			0x21b96618a8860d1cULL,
			0xe79b8e27527b9503ULL,
			0xed27a55bff283c72ULL,
			0x296714afea531707ULL,
			0x4f3f143eb96b6e1bULL,
			0x151d890e14ee1886ULL,
			0x51e4b21d8441ed30ULL,
			0xa868b2004afd0e40ULL,
			0x9a2224f1e39312a1ULL,
			0xef6f9708eb13abd0ULL,
			0x9a299fdefe4834aeULL,
			0x8d96c64cf42df2f7ULL,
			0x7146918f749f7785ULL,
			0xa466526a54a6a0a3ULL,
			0x39a2d3b424827d13ULL,
			0x2a61398e09c08df1ULL,
			0xf8cae43e3bd69f9dULL,
			0x585023c484aa76d5ULL,
			0x35f9bd446696afe6ULL,
			0xd75b7e0987765808ULL,
			0xd85a7ceb12868a0dULL,
			0xb7b5c9ea34e6a6e2ULL,
			0x0970c9ad6c9d1bb4ULL,
			0xd001dc034957d3f1ULL,
			0x35640601c78384feULL,
			0x26ca57cd92a3c6baULL,
			0x9d2ce3f133aacaedULL,
			0x1c9c2eaf0e9cd2e9ULL,
			0x814b74d3e158ebadULL,
#endif
		};

		template <unsigned Divisor, typename Fixed>
		constexpr unsigned center_fraction(Fixed & fraction, bool & negative) noexcept
		{
			static_assert(Divisor == 2 || Divisor == 32);

			// For pi/32, keep the same fixed-point product and read two more integer bits.
			constexpr int fraction_bits = support::value_bits<Fixed> - (Divisor == 32 ? 6 : 4);
			const auto half_units		= static_cast<unsigned>(fraction >> (fraction_bits - 1));
			const unsigned multiple		= (half_units + 1U) / 2;
			const unsigned phase		= (negative ? 0U - multiple : multiple) & (2 * Divisor - 1);
			if ((half_units & 1U) != 0)
			{
				// Subtract before conversion so a remainder just below a multiple keeps its low bits.
				fraction = Fixed{} - fraction;
				negative = !negative;
			}

			fraction &= support::mask_trailing_ones<Fixed, fraction_bits>();
			return phase;
		}

		template <unsigned Divisor, typename Fixed, typename T>
		constexpr unsigned finish_reduction(Fixed fraction, bool negative, T & y, T * tail) noexcept
		{
			using Out			= support::fp::FPBits<T>;
			constexpr int width = support::value_bits<Fixed> - (Divisor == 32 ? 6 : 4);
			const unsigned k	= center_fraction<Divisor>(fraction, negative);

			const int leading = support::countl_zero(fraction) - (Divisor == 32 ? 6 : 4);
			fraction <<= leading;
			auto scale = Out::one();
			scale.set_biased_exponent(static_cast<typename Out::storage_type>(Out::exponent_bias - leading));
			const T signed_scale = negative ? -scale.get_val() : scale.get_val();

			// The 26-bit fraction times the 27-bit leading part of pi/2 is exact in binary64.
			const T r_hi = static_cast<T>(static_cast<cpp::uint32_t>(fraction >> (width - 26))) * static_cast<T>(0x1p-26);
			T r_lo		 = static_cast<T>(static_cast<cpp::uint64_t>(fraction >> (width - 90))) * static_cast<T>(0x1p-90);
			if constexpr (cpp::numeric_limits<T>::digits > 64)
			{
				r_lo += static_cast<T>(static_cast<cpp::uint64_t>(fraction >> (width - 154))) * static_cast<T>(0x1p-154);
			}

			constexpr T pi_hi = static_cast<T>(0x1.921fb54p0L * (2.0L / Divisor));
			constexpr T pi_lo = static_cast<T>(0x1.10b4611a62633145c06e0e68948127p-30L * (2.0L / Divisor));
			const T hi		  = r_hi * pi_hi;
			const T lo		  = r_hi * pi_lo + r_lo * (pi_hi + pi_lo);
			const T angle	  = support::fp::narrow_eval(hi + lo);
			y				  = angle * signed_scale;
			if (tail != nullptr)
			{
				*tail = ((hi - angle) + lo) * signed_scale;
			}

			return k;
		}

		template <unsigned Divisor = 32>
		CCM_NEVER_INLINE constexpr unsigned payne_hanek_reduce(double x, double & y, double * tail = nullptr) noexcept
		{
			using Wide = types::uint128_t;
			const support::fp::FPBits<double> bits(x);

			// For 32/pi keep 122 fractional bits. For 2/pi keep 124 and shift two fewer.
			const auto offset		= static_cast<unsigned>(bits.get_exponent() + (Divisor == 2 ? 70 : 72));
			const cpp::size_t index = offset / 64;
			const unsigned shift	= offset % 64;
#ifdef CCM_TYPES_HAS_INT128
			const Wide mantissa{bits.get_explicit_mantissa()};
			const Wide leading = EIGHT_OVER_PI[index];
			const Wide lower   = mantissa * EIGHT_OVER_PI[index + 2] + ((mantissa * EIGHT_OVER_PI[index + 3]) >> 64);
			const Wide upper   = mantissa * ((leading << 64) | EIGHT_OVER_PI[index + 1]) + (lower >> 64);
			const Wide fixed   = (upper << shift) | (static_cast<Wide>(static_cast<cpp::uint64_t>(lower)) >> (64 - shift));
#else
			const auto mantissa = bits.get_explicit_mantissa();
			Wide lower{{EIGHT_OVER_PI[index + 3], EIGHT_OVER_PI[index + 2]}};
			Wide upper{{EIGHT_OVER_PI[index + 1], EIGHT_OVER_PI[index]}};
			const auto carry = lower.mul(mantissa);
			upper.mul(mantissa);
			const Wide fixed = ((upper + carry) << shift) | (Wide{lower[1]} >> (64 - shift));
#endif

			return finish_reduction<Divisor>(fixed, bits.is_neg(), y, tail);
		}

		template <cpp::size_t Width, typename T>
		constexpr types::UInt<Width> half_pi_product(support::fp::FPBits<T> bits) noexcept
		{
			constexpr int digits	= cpp::numeric_limits<T>::digits;
			const auto offset		= static_cast<unsigned>(bits.get_exponent() + 123 - digits);
			const cpp::size_t index = offset / 64;
			const unsigned shift	= offset % 64;

			// Reserve three guard words for the significand product and the alignment shift.
			types::UInt<Width + 192> window{};
			constexpr cpp::size_t words = decltype(window)::WORD_COUNT;

			for (cpp::size_t i = 0; i < words; ++i)
			{
				window[words - 1 - i] = EIGHT_OVER_PI[index + i];
			}

			if constexpr (digits <= 64)
			{
				window.mul(static_cast<cpp::uint64_t>(bits.get_explicit_mantissa()));
				return window >> (192 - shift);
			}
			else
			{
				const types::UInt<128> mantissa{bits.get_explicit_mantissa()};
				return window.ful_mul(mantissa) >> (192 - shift);
			}
		}
	} // namespace impl::sincos_ph

CCM_END_INTERNAL_NAMESPACE

/// \endcond
