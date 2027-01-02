/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include <ccmath/math/power/pow.hpp>

#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace
{
	using Bits = ccm::_internal::support::fp::FPBits<double>;
	using ccm::_internal::gen::impl::internal::impl::pow_int_detail::round_small_dyadic;

	struct Witness
	{
		double x, y;
		int numerator, degree;
		std::uint64_t lo;
	};

	bool replay(const Witness & w, int mode)
	{
		volatile double x = w.x, y = w.y;
		const auto expected = w.lo + static_cast<unsigned>(mode == FE_UPWARD);
		const auto generic	= Bits(ccm::_internal::gen::pow_gen<double>(x, y)).uintval();
		const auto api		= Bits(ccm::pow<double>(x, y)).uintval();
		if (generic != expected || api != expected)
		{
			std::fprintf(stderr,
						 "x=%a y=%a mode=%d: generic=%a public=%a expected=%a\n",
						 w.x,
						 w.y,
						 mode,
						 Bits(generic).get_val(),
						 Bits(api).get_val(),
						 Bits(expected).get_val());
			return false;
		}

		// Seeds below and above the true cell exercise both directions of the bracket search.
		const Bits base(w.x);

		for (const auto seed : {0.0, Bits(w.lo).get_val(), std::numeric_limits<double>::max()})
		{
			const double got = round_small_dyadic<63, 32>(base.get_explicit_mantissa(), base.get_explicit_exponent(), w.numerator, w.degree, seed);
			if (Bits(got).uintval() != expected)
			{
				std::fprintf(stderr, "x=%a y=%a mode=%d seed=%a: fallback=%a expected=%a\n", w.x, w.y, mode, seed, got, Bits(expected).get_val());
				return false;
			}
		}

		return true;
	}
} // namespace

int main()
{
	static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);
	constexpr Witness tie{6561., 4.25, 17, 4, 0x434d9fe779881944ULL};
	constexpr Witness tiny{0x1.fffffffffff8p-865, 0x1.08p+0, 33, 32, 0x083fffffffffff7cULL};
	static_assert(Bits(tie.x).uintval() == 0x40b9a10000000000ULL && Bits(tie.y).uintval() == 0x4011000000000000ULL);
	static_assert(Bits(tiny.x).uintval() == 0x09efffffffffff80ULL && Bits(tiny.y).uintval() == 0x3ff0800000000000ULL);
	const int saved = std::fegetround();
	bool ok			= true;

	for (const auto mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
	{
		if (std::fesetround(mode) != 0 || std::fegetround() != mode)
		{
			return 2;
		}

		ok = replay(tie, mode) && ok;
		ok = replay(tiny, mode) && ok;
	}

	if (std::fesetround(saved) != 0 || !ok)
	{
		return 1;
	}

	std::puts("Two encoded powers: all four modes match in public pow, generic pow, and the fallback from three seeds");
	return 0;
}
