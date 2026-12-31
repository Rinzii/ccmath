// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "ccmath/__internal/types/double_double.hpp"
#include "mpfr_scalar.hpp"

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <random>

namespace
{
	using namespace ccm::test::oracle;

	bool campaign(int mode)
	{
		if (std::fesetround(mode) != 0)
		{
			return false;
		}

		mpfr_scratch<3> ref;
		ref.ensure(53);
		const auto rnd = fe_to_mpfr_rounding(mode);
		std::mt19937_64 gen(0xd0b1ef00);
		unsigned wrong = 0, checks = 0;
		const auto operand = [&](int e)
		{
			const auto raw = (gen() & 0x800fffffffffffffULL) | (static_cast<std::uint64_t>(e + 1023) << 52);
			return ccm::_internal::support::bit_cast<double>(static_cast<std::uint64_t>(raw));
		};

		const auto test = [&](double x, double y, double z)
		{
			// Nonzero results in this campaign are guaranteed normal.
			mpfr_set_d(ref.in[0], x, MPFR_RNDN);
			mpfr_set_d(ref.in[1], y, MPFR_RNDN);
			mpfr_set_d(ref.in[2], z, MPFR_RNDN);
			const bool exact	= mpfr_fma(ref.out, ref.in[0], ref.in[1], ref.in[2], rnd) == 0;
			const double wanted = mpfr_get_d(ref.out, rnd);
			volatile double a = x, b = y, c = z;

			for (bool sticky : {false, true})
			{
				std::feclearexcept(FE_ALL_EXCEPT);
				if (sticky)
				{
					const volatile double one			   = 1.0;
					[[maybe_unused]] volatile double third = one / 3.0;
				}

				const int initial = std::fetestexcept(FE_ALL_EXCEPT);
				errno			  = 0;
				const double got  = ccm::_internal::types::exact_fma(a, b, c);
				const int flags	  = std::fetestexcept(FE_ALL_EXCEPT);
				++checks;
				const bool hardware = ccm::_internal::rt::has_native_fma<double>;
				const int expected	= initial | ((hardware && !exact) ? FE_INEXACT : 0);
				if ((got != wanted || std::signbit(got) != std::signbit(wanted) || flags != expected || sticky != bool(initial & FE_INEXACT) || errno) &&
					++wrong <= 6)
				{
					std::printf("exact_fma(%a,%a,%a) got %a expected %a, flags %x expected %x, initial %x\n", x, y, z, got, wanted, flags, expected, initial);
				}
			}
		};

		for (int e : {-991, -990, -901, -900, -512, -52, -1, 0, 1, 52, 512, 900, 989, 990, 991})
		{
			for (int ez : {-901, -900, -53, -1, 0, 1, 989, 990, 991})
			{
				const double x = std::ldexp(1.0, e), y = std::ldexp(1.0, -e);
				test(x, y, -1.0);
				test(-x, y, 1.0);
				test(operand(e), operand(-e), operand(ez));
			}
		}

		for (int k = 0; k < 16384; ++k)
		{
			const int ex = static_cast<int>(gen() % 1981) - 990;
			const int ey = static_cast<int>(gen() % 1981) - 990;
			if (ex + ey < -901 || ex + ey > 991)
			{
				continue;
			}

			const double x = operand(ex), y = operand(ey);
			test(x, y, operand(static_cast<int>(gen() % 1893) - 901));
			test(x, y, -(x * y));
			test(x, y, operand(ex + ey - 53));
		}

		std::printf("exact_fma mode %d, %u checks, %u mismatches\n", mode, checks, wrong);
		return wrong == 0;
	}
} // namespace

int main()
{
	bool ok = true;

	for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
	{
		ok = campaign(mode) && ok;
	}

	return std::fesetround(FE_TONEAREST) == 0 && ok ? 0 : 1;
}
