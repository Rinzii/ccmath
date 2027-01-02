/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// The x87 carry branch in FPStorage uses assert.
#include "ccmath/__internal/support/fp/fp_bits.hpp"

#include <array>
#include <cstddef>
#include <cstdint> // IWYU pragma: keep
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
	namespace fp = ccm::_internal::support::fp;
	using ccm::_internal::types::Sign;

	struct Limbs
	{
		std::uint64_t high, low;
	};

	template <class U>
	U pack(Limbs w)
	{
		if constexpr (sizeof(U) > sizeof(std::uint64_t))
		{
			return (U(w.high) << 64) | U(w.low);
		}
		else
		{
			return static_cast<U>(w.low);
		}
	}

	template <class U>
	Limbs unpack(U w)
	{
		if constexpr (sizeof(U) > sizeof(std::uint64_t))
		{
			return {static_cast<std::uint64_t>(w >> 64), static_cast<std::uint64_t>(w)};
		}
		else
		{
			return {0, static_cast<std::uint64_t>(w)};
		}
	}

	template <class B, bool Extended>
	auto evaluate(const std::string & op, B x, typename B::storage_type a) -> typename B::storage_type
	{
		using U		 = typename B::storage_type;
		const Sign s = x.sign();
		if (op == "flags")
		{
			const std::array flags{x.is_zero(),
								   x.is_inf(),
								   x.is_nan(),
								   x.is_quiet_nan(),
								   x.is_signaling_nan(),
								   x.is_finite(),
								   x.is_subnormal(),
								   x.is_normal(),
								   x.is_neg(),
								   x.is_pos(),
								   x.is_inf_or_nan()};
			unsigned mask = 0;

			for (unsigned i = 0; i < flags.size(); ++i)
			{
				mask |= static_cast<unsigned>(flags[i]) << i;
			}

			return U(mask);
		}

		if (op == "compare")
		{
			return U(static_cast<unsigned>(x == B(a)) + 2U * static_cast<unsigned>(x != B(a)));
		}

		if (op == "uint")
		{
			return x.uintval();
		}

		if (op == "biased")
		{
			return U(x.get_biased_exponent());
		}

		if (op == "exp")
		{
			return U(static_cast<std::uint32_t>(x.get_exponent()));
		}

		if (op == "explicit_exp")
		{
			return U(static_cast<std::uint32_t>(x.get_explicit_exponent()));
		}

		if (op == "mant")
		{
			return x.get_mantissa();
		}

		if (op == "explicit_mant")
		{
			return x.get_explicit_mantissa();
		}

		if (op == "abs")
		{
			return x.abs().uintval();
		}

		if (op == "next")
		{
			return x.next_toward_inf().uintval();
		}

		if (op == "inward")
		{
			return x.step_magnitude(false).uintval();
		}

		if (op == "zero")
		{
			return B::zero(s).uintval();
		}

		if (op == "one")
		{
			return B::one(s).uintval();
		}

		if (op == "min_sub")
		{
			return B::min_subnormal(s).uintval();
		}

		if (op == "max_sub")
		{
			return B::max_subnormal(s).uintval();
		}

		if (op == "min_norm")
		{
			return B::min_normal(s).uintval();
		}

		if (op == "max_norm")
		{
			return B::max_normal(s).uintval();
		}

		if (op == "inf")
		{
			return B::inf(s).uintval();
		}

		if (op == "qnan")
		{
			return B::quiet_nan(s, a).uintval();
		}

		if (op == "snan")
		{
			return B::signaling_nan(s, a).uintval();
		}

		if (op == "create")
		{
			return B::create_value(s, a, x.uintval()).uintval();
		}

		if constexpr (Extended)
		{
			if (op == "j")
			{
				return U(x.get_implicit_bit());
			}

			if (op == "set_j")
			{
				x.set_implicit_bit(a != U(0));
				return x.uintval();
			}
		}

		if (op == "set_sign")
		{
			x.set_sign(a != U(0) ? Sign::NEG : Sign::POS);
		}
		else if (op == "set_uint")
		{
			x.set_uintval(a);
		}
		else if (op == "set_mant")
		{
			x.set_mantissa(a);
		}
		else if (op == "set_sig")
		{
			x.set_significand(a);
		}
		else if (op == "set_exp")
		{
			x.set_biased_exponent(a);
		}
		else
		{
			throw std::runtime_error("Unknown FPBits operation: " + op);
		}

		return x.uintval();
	}

	template <class B, bool Extended = false>
	Limbs replay(const std::string & op, Limbs raw, Limbs arg)
	{
		using U = typename B::storage_type;
		return unpack(evaluate<B, Extended>(op, B(pack<U>(raw)), pack<U>(arg)));
	}

	template <fp::FPType F>
	using ExtendedBits = std::conditional_t<fp::get_fp_type<long double>() == F, fp::FPBits<long double>, fp::internal::FPRep<F>>;
} // namespace

int main(int argc, char ** argv)
{
	if (argc != 2)
	{
		return 2;
	}

	std::ifstream rows(argv[1]);
	std::string tag, op;
	std::size_t count = 0;
	unsigned formats  = 0;

	while (rows >> tag && tag != "end")
	{
		Limbs x{}, arg{}, expected{}, actual{};
		if (!(rows >> op >> x.high >> x.low >> arg.high >> arg.low >> expected.high >> expected.low))
		{
			return 2;
		}

		if (tag == "32")
		{
			formats |= 1U;
			actual = replay<fp::FPBits<float>>(op, x, arg);
		}
		else if (tag == "64")
		{
			formats |= 2U;
			actual = replay<fp::FPBits<double>>(op, x, arg);
		}
		else if (tag == "80")
		{
			formats |= 4U;
			actual = replay<ExtendedBits<fp::FPType::eBinary80>, true>(op, x, arg);
		}
		else if (tag == "128")
		{
			formats |= 8U;
			actual = replay<ExtendedBits<fp::FPType::eBinary128>>(op, x, arg);
		}
		else
		{
			return 2;
		}

		if (actual.high != expected.high || actual.low != expected.low)
		{
			std::cerr << "mismatch " << tag << ' ' << op << " raw " << x.high << ':' << x.low << " arg " << arg.high << ':' << arg.low << " expected "
					  << expected.high << ':' << expected.low << " got " << actual.high << ':' << actual.low << '\n';
			return 1;
		}

		++count;
	}

	std::size_t declared = 0;
	if (tag != "end" || !(rows >> declared) || count == 0 || declared != count || formats != 15 || (rows >> op))
	{
		return 2;
	}

	std::cout << "FPBits: " << count << " operation results agree with Lean across four representation formats\n";
}
