#pragma once

#include "../../../math/nearest/__trunc/kernel.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../types/normalized_float.hpp"
#include "../expo/long_double_impl.hpp"
#include "../extended_precision.hpp"
#include "../fmanip/ldexp_impl.hpp"
#include "../trig/sincos_long_double_impl.hpp"

#include <cerrno>
#include <cstddef>
#include <limits>

namespace ccm::_internal::impl::extended
{
	inline constexpr Pair log_pi		  = sum(0x1.250d048e7a1bd0bep+0L, -0xa.06a93957bc0b667a192240c4c0d9f91cc8p-68L);
	inline constexpr Pair log_sqrt_two_pi = sum(0xe.b3f8e4325f5a535p-4L, -0x6.b436ffebbe6dfdc304f7072ecba74b221398p-68L);

	inline constexpr Pair log_gamma_at_two[] = {
		sum(0x6.c3b981c824f385bp-4L, 0x2.e41c07efead34a95e3133c509a33fe6f3fc4p-68L),
		sum(0x5.28d3312983e99188p-4L, -0xc.276eddff4531a14a3772557ee9d274cca7dp-72L),
		sum(-0x1.13e001a557606812p-4L, -0x5.d0741df7857fb3b2ae7f3b26dbc01f45c34p-72L),
		sum(0x5.44c8ab1f6120dbp-8L, -0x3.76f77348d6e5021d3ca767a3febd3690b80cp-72L),
		sum(-0x1.e404fc218f5f186ep-8L, 0x9.89f3c7accf1fc30cd17e56a467b512899f5p-76L),
		sum(0xb.d6eb756db617ea5p-12L, -0x7.828c7fd7f46ebd9feef24e5374afe300b31p-76L),
		sum(-0x4.e2b170afe381f3bp-12L, 0x2.60e7ece764293932daf42f0e62b56856ac6p-76L),
		sum(0x2.166d5f0c72dd17ccp-12L, -0xc.6b64494b36648f218d1ec56ca04fb56ed09p-80L),
		sum(-0xe.9fea63b697e3e38p-16L, -0x3.aa3033447d29cb5a992b9b43b1a3f1d3b3c8p-80L),
		sum(0x6.849ec3c5f5968ce8p-16L, 0x1.84d5380133c842e22cfd425a145bf5debe34p-80L),
		sum(-0x2.f1bcb7af903dde5cp-16L, -0x1.fabe321b8599b0967e5502355b9e24d2aba4p-80L),
		sum(0x1.580dcee66eb0224cp-16L, 0xa.e964b1ee4445802773a85389f7c34cc3679p-88L),
		sum(-0x9.e5e4b1e7112142bp-20L, -0x5.23270559aea87d7c85a6d83b475cbf2e8828p-84L),
		sum(0x4.965e8e7cd2aae408p-20L, -0x1.11462a7d80a1c601c1a9ec06d4fed3260e5cp-84L),
		sum(-0x2.2365d6ecf2a8239p-20L, 0x1.29e334a738caf03d3cb62e06d66a8ba04fp-84L),
		sum(0x1.0064cdeb22f0f3ap-20L, 0x2.ad5ffb78216b06800b7b1379c46839baebe8p-88L),
		sum(-0x7.8980364f3f4baedp-24L, 0xa.c39e5c1065451d5660b47d08c67af7df67ap-92L),
		sum(0x3.8ed7767e0f49aeccp-24L, 0x1.15bbbb4da91e6ceb9fd3834976bad0b9cebp-88L),
		sum(-0x1.af5a6cbbf8a97658p-24L, 0x3.7605a49f077ca1017cd3614079660af2b338p-92L),
		sum(0xc.cdc9e1038587a06p-28L, 0x4.e2c8e6c84f4f593d8754cb9fbf089e4e86f8p-92L),
	};

	inline constexpr long double log_gamma_tail[] = {
		-0x6.18b1cd37cfab1b32802bec0da05eap-28L,  0x2.e8d3b599f5b9964b163b98a2abbea4p-28L,	-0x1.6434a8447aead035ee5dbf0edf9984p-28L,
		0xa.aad43bffe9614f15f341b2b789db1p-32L,	  -0x5.1ec59e496343904f36e0e854e3d0fp-32L,	0x2.762ba565f82178a1824044535d34a8p-32L,
		-0x1.2f69a9fabe3df97a755322ce1db5bap-32L, 0x9.2499519ba1a620c1053848a11d1b1p-36L,	-0x4.69f09bb0948f14f4ebdb4a04b4a32p-36L,
		0x2.2222dcd27db2f1c7e595b0c01cae38p-36L,  -0x1.08424cbc543d8281df041b793d4b68p-36L, 0x8.0001371fb227a6a8d4c0a99112be1p-40L,
		-0x3.e0f8a29f93e14175b6be545ac089d8p-40L, 0x1.e1e2026aafcd7a755e9e6b1e7809cep-40L,	-0xe.a0eab72f7170ebc76b2d8312a1eefp-44L,
		0x7.1c71fdbc438dafef8b89b2cc0dd18p-44L,	  -0x3.759f344f79135ad6977a87ebdc6fb4p-44L, 0x1.af28718a10d6e281afe37085970dd4p-44L,
		-0xd.20d22b01f2dad3a82c61bda4df813p-48L,  0x6.6666701c5bba2c61ef06fbca44c4p-48L,	-0x3.1f38351bf3aefcc4b525771cdbf368p-48L,
		0x1.8618628d28904cc5056234aef19e16p-48L,  -0xb.e82fa618e2b02e377416f9867054ap-52L,	0x5.d1745ed5ae9299d38bc00d70a31df8p-52L,
		-0x2.d82d8369ac8acd768b972e487b231p-52L,  0x1.642c85c023d9c887eb79bca14270eep-52L,	-0xa.e4c416c12f4e4d1b81c81b7e82922p-56L,
		0x5.555555a62a198e7ae4324ba85228b8p-56L,  -0x2.9cbc150045791b5d188ddc293f9fb4p-56L, 0x1.47ae14838081e882e7b3e6f672f584p-56L,
		-0xa.0a0a0a371f189e4773ea130b49f6bp-60L,  0x4.ec4ec4fb0bce82838b60f5a29719bp-60L,	-0x2.6a439f6a410b2912d88551e5d882acp-60L,
		0x1.2f684bdba6a9922daac30b4be8c906p-60L,  -0x9.4f2094fa4b39d9c21ed3d0f2dd7c2p-64L,	0x4.92492494fd32eee8b0f6cb3584cd6p-64L,
		-0x2.3ee08fb906916d4db311c7b74da2ap-64L,  0x1.1a7b9611f1f7bb412d63f4093ef564p-64L,	-0x8.ad8f2fbc18c7a155b85fd5ad7dd8bp-68L,
		0x4.44444444c3db08b4465f1bb17be3bp-68L,	  -0x2.192e29f7c51c72be9a90fe832488p-68L,	0x1.084210842ec0622f5ebbc3136b7caep-68L,
		-0x8.20820820ca0a23d40f05a4b6b546bp-72L,  0x4.0000000017a0a91594edbdf68a28d8p-72L,	-0x1.f81f81f827432bad7bb5b828fe55fap-72L,
		0xf.83e0f83e383f32fd1fc4c2ce64a13p-76L,	  -0x7.a44c6afc3b39aff2003e0c226d6fap-76L,	0x3.c3c3c3c3c8284796ee82ce9a522c38p-76L,
		-0x1.dae6076b998f1647d2ae0fcb4beff2p-76L, 0xe.a0ea0ea0f1a4a5e4c89a613d68856p-80L,	-0x7.3615a240e940ed345527eafdbe6b78p-80L,
		0x3.8e38e38e39b5577391530c0a7a4a98p-80L,  -0x1.c0e070381c52ff87043c08a19882f4p-80L,
	};

	inline constexpr Pair stirling_coefficients[] = {
		sum(0x1.5555555555555556p-4L, -0xa.aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaabp-72L),
		sum(-0xb.60b60b60b60b60bp-12L, -0x6.0b60b60b60b60b60b60b60b60b60b60b60b8p-76L),
		sum(0x3.4034034034034034p-12L, 0x3.403403403403403403403403403403403404p-84L),
		sum(-0x2.7027027027027028p-12L, 0xf.d8fd8fd8fd8fd8fd8fd8fd8fd8fd8fd8fd9p-80L),
	};

	inline constexpr long double stirling_tail[] = {
		0x3.72a3c5631fe46ae1d4e700dca8f158p-12L,
		-0x7.daac36664f1f207daac36664f1f208p-12L,
		0x1.a41a41a41a41a41a41a41a41a41a42p-8L,
		-0x7.90a1b2c3d4e5f708192a3b4c5d6e8p-8L,
		0x2.dfd2c703c0cfff430edfd2c703c0dp-4L,
		-0x1.6476701181f39edbdb9ce625987d4cp+0L,
		0xd.672219167002d3a7a9c886459c00bp+0L,
		-0x9.cd9292e6660d55b3f712eb9e07ca4p+4L,
		0x8.911a740da740da740da740da740dap+8L,
		-0x8.d0cc570e255bf59ff6eec24b48ff2p+12L,
		0xa.8d1044d3708d1c219ee4fdc4469cdp+16L,
		-0xe.8844d8a169abbc406169abbc40617p+20L,
		0x1.6d29a0f6433b79890cede62433b798p+28L,
		-0x2.88a233b3c8cddaba9809357125d858p+32L,
		0x5.0dde6f27500939a85c40939a85c408p+36L,
		-0xb.4005bde03d4642a243581714af643p+40L,
		0x1.bc8cd6f8f1f755c78753cdb5d5c8dcp+48L,
		-0x4.bbebb143bb94de5a0284fa7ec4232p+52L,
	};

	template <std::size_t N, std::size_t M>
	[[nodiscard]] constexpr Pair gamma_polynomial(Pair x, const Pair (&coefficients)[N], const long double (&tail)[M]) noexcept
	{
		long double low = tail[M - 1];
		for (std::size_t k = M - 1; k > 0; --k)
		{
			low = tail[k - 1] + x.hi * low;
		}

		Pair series{low, 0.0L};
		for (std::size_t k = N; k > 0; --k)
		{
			series = add(coefficients[k - 1], multiply(x, series));
		}

		return series;
	}

	[[nodiscard]] constexpr Pair log_magnitude(Pair x) noexcept
	{
		const long double magnitude = support::fp::FPBits<long double>{x.hi}.abs().get_val();
		return add(logarithm(magnitude), {x.lo / x.hi, 0.0L});
	}

	[[nodiscard]] constexpr Pair log_gamma_shifted(long double x) noexcept
	{
		const int nearest  = static_cast<int>(x + (x < 0.0L ? -0.5L : 0.5L));
		const Pair offset  = sum(x, -static_cast<long double>(nearest));
		const Pair reduced = multiply(offset, gamma_polynomial(offset, log_gamma_at_two, log_gamma_tail));
		if (nearest == 2)
		{
			return reduced;
		}

		Pair factors{1.0L, 0.0L};
		if (nearest < 2)
		{
			for (int k = 0; k < 2 - nearest; ++k)
			{
				factors = multiply(factors, sum(x, static_cast<long double>(k)));
			}

			return add(reduced, negate(log_magnitude(factors)));
		}

		for (int k = 1; k <= nearest - 2; ++k)
		{
			factors = multiply(factors, sum(x, -static_cast<long double>(k)));
		}

		return add(reduced, log_magnitude(factors));
	}

	[[nodiscard]] constexpr Pair log_gamma_stirling(long double x) noexcept
	{
		const Pair log_x = logarithm(x);
		if (x > 4.0L / std::numeric_limits<long double>::epsilon())
		{
			types::NormalizedFloat<long double> normal{x};
			const int exponent = normal.exponent;
			normal.exponent	   = 0;
			const Pair leading = multiply({static_cast<long double>(normal), 0.0L}, add(log_x, {-1.0L, 0.0L}));
			return {ldexp_impl(leading.hi, exponent), 0.0L};
		}

		const Pair inverse = divide({1.0L, 0.0L}, {x, 0.0L});
		const Pair series  = gamma_polynomial(multiply(inverse, inverse), stirling_coefficients, stirling_tail);
		const Pair leading = add(multiply(sum(x, -0.5L), log_x), {-x, 0.0L});
		return add(leading, add(log_sqrt_two_pi, multiply(inverse, series)));
	}

	[[nodiscard]] constexpr Pair log_gamma_magnitude(long double x, long double magnitude, long double integer) noexcept
	{
		if (magnitude < 32.0L)
		{
			return log_gamma_shifted(x);
		}

		const Pair positive = log_gamma_stirling(magnitude);
		if (x > 0.0L)
		{
			return positive;
		}

		const long double fraction = magnitude - integer;
		const long double distance = fraction > 0.5L ? 1.0L - fraction : fraction;
		const bool cosine		   = distance > 0.25L;
		const Pair radians		   = multiply(half_pi, {cosine ? 1.0L - 2.0L * distance : 2.0L * distance, 0.0L});
		const Pair square		   = negate(multiply(radians, radians));
		const Pair sine			   = cosine ? reduced_cosine(square) : reduced_sine(radians, square);
		return add(add(log_pi, negate(log_magnitude(sine))), negate(add(positive, logarithm(magnitude))));
	}

	[[nodiscard]] constexpr long double gamma_impl(long double x, bool logarithmic) noexcept
	{
		using Bits = support::fp::FPBits<long double>;
		const Bits bits{x};
		if (bits.is_nan())
		{
			return support::fp::nan_from_inputs(x);
		}

		if (bits.is_inf() && (logarithmic || !bits.is_neg()))
		{
			return Bits::inf().get_val();
		}

		const long double magnitude = bits.abs().get_val();
		const long double integer	= gen::trunc_gen(magnitude);
		if (bits.is_zero() || (bits.is_neg() && magnitude == integer))
		{
			if (logarithmic || bits.is_zero())
			{
				support::fenv::set_errno_if_required(ERANGE);
				support::fenv::raise_except_if_required(CCM_FE_DIVBYZERO);
				return Bits::inf(logarithmic ? types::Sign::POS : bits.sign()).get_val();
			}

			support::fenv::set_errno_if_required(EDOM);
			support::fenv::raise_except_if_required(CCM_FE_INVALID);
			return Bits::quiet_nan().get_val();
		}

		if (magnitude < std::numeric_limits<long double>::epsilon() * 0.125L)
		{
			if (logarithmic)
			{
				return -logarithm(magnitude).hi;
			}

			return magnitude <= std::numeric_limits<long double>::min() * 0.25L ? support::fp::overflow_result<long double>(bits.sign()) : 1.0L / x;
		}

		if (x == 1.0L || x == 2.0L)
		{
			return logarithmic ? 0.0L : 1.0L;
		}

		const bool negative	   = bits.is_neg() && gen::trunc_gen(0.5L * integer) == 0.5L * integer;
		const types::Sign sign = negative ? types::Sign::NEG : types::Sign::POS;
		if (!logarithmic)
		{
			if (magnitude >= 1800.0L)
			{
				return bits.is_neg() ? support::fp::underflow_result<long double>(sign) : support::fp::overflow_result<long double>();
			}

			if (x == integer && x <= 32.0L)
			{
				Pair factorial{1.0L, 0.0L};
				for (int k = 2; k < static_cast<int>(x); ++k)
				{
					factorial = multiply(factorial, {static_cast<long double>(k), 0.0L});
				}

				return factorial.hi;
			}
		}

		const Pair log_value = log_gamma_magnitude(x, magnitude, integer);
		return logarithmic ? log_value.hi : exponential(log_value, ExpKind::natural, sign);
	}
} // namespace ccm::_internal::impl::extended
