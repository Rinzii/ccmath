// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "ccmath/math/trig/tan.hpp"
#include "mpfr_scalar.hpp"

#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>
#include <type_traits>

namespace
{
	using namespace ccm::test::oracle;

	template <class T>
	bool run()
	{
		using Limits = std::numeric_limits<T>;
		using Word	 = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		mpfr_scratch<1> ref;

		// For subnormal x, tan(x)-x is smaller than half a spacing.
		ref.ensure(Limits::digits);
		mpfr_scratch<2> angle;
		angle.ensure(192);
		mpfr_const_pi(angle.in[0], MPFR_RNDN);
		mpfr_div_2ui(angle.in[0], angle.in[0], 1, MPFR_RNDN);
		std::size_t checked = 0;
		unsigned failures	= 0;

		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			const auto rounding = fe_to_mpfr_rounding(mode);
			if (std::fesetround(mode) != 0)
			{
				return false;
			}

			const auto check = [&](T x)
			{
				volatile T input = x;
				const T actual	 = ccm::tan(input);
				mpfr_set_scalar(ref.in[0], x);
				mpfr_tan(ref.out, ref.in[0], rounding);
				const T expected = mpfr_get_scalar<T>(ref.out, rounding);
				++checked;
				if ((actual != expected || std::signbit(actual) != std::signbit(expected)) && ++failures <= 8)
				{
					std::printf("tan(%a) at precision %d mode %d gave %a, wanted %a\n",
								static_cast<double>(x),
								Limits::digits,
								mode,
								static_cast<double>(actual),
								static_cast<double>(expected));
				}
			};

			const auto neighbors = [&](T x)
			{
				for (T y : {std::nextafter(x, -Limits::infinity()), x, std::nextafter(x, Limits::infinity())})
				{
					if (std::isfinite(y))
					{
						check(y);
						check(-y);
					}
				}
			};

			for (T x : {T(0), Limits::min(), Limits::max(), T(0x1p-27), T(0x1p-13), T(0.5), T(0x1p22)})
			{
				neighbors(x);
			}

			for (unsigned q : {0U, 1U, 2U, 3U, 19U, 2048U, 2049U, 2670176U, 2670177U, 2670178U, 2670179U, 1U << 28})
			{
				mpfr_mul_ui(angle.in[1], angle.in[0], q, MPFR_RNDN);

				for (int j = -101; j <= 101; ++j)
				{
					mpfr_add_d(angle.out, angle.in[1], static_cast<double>(j) / 128.0, MPFR_RNDN);
					neighbors(mpfr_get_scalar<T>(angle.out, MPFR_RNDN));
				}
			}

			// Odd multiples of pi/2 use the reciprocal and even ones approach zero.
			for (unsigned k : {29U, 29327U, 204551U, 409102U, 1081409U, 2162818U})
			{
				mpfr_mul_ui(angle.out, angle.in[0], k, MPFR_RNDN);
				neighbors(mpfr_get_scalar<T>(angle.out, MPFR_RNDN));
			}

			std::mt19937_64 random(0xaf12c1UL);

			for (unsigned j = 0; j < 16384; ++j)
			{
				check(static_cast<T>(static_cast<int>(random() & 0xffffffU) - 0x800000) * T(0x1p-20));
				const auto bits = static_cast<Word>(random());
				T x{};
				std::memcpy(&x, &bits, sizeof(T));
				if (std::isfinite(x))
				{
					check(x);
				}
			}
		}

		if (std::fesetround(FE_TONEAREST) != 0)
		{
			return false;
		}

		std::printf("tan at precision %d, %zu comparisons across four modes, %u different from MPFR\n", Limits::digits, checked, failures);
		return failures == 0;
	}
} // namespace

int main()
{
	const bool single = run<float>();
	return run<double>() && single ? 0 : 1;
}
