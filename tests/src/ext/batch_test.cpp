// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <gtest/gtest.h>

#include <ccmath/ext/batch.hpp>
#include <ccmath/math/basic/fmod.hpp>
#include <ccmath/math/basic/remainder.hpp>
#include <ccmath/math/basic/remquo.hpp>
#include <ccmath/math/compare/isnan.hpp>
#include <ccmath/math/compare/signbit.hpp>

#include <array>
#include <cerrno>
#include <cfenv>
#include <cstddef>
#include <limits>

namespace
{
	template <typename T>
	constexpr bool compile_time_remainders()
	{
		const T x[]{T(-5), T(6), T(7)};
		T y[]{T(2), T(2), T(2)};
		T result[3]{};
		int bits[3]{};
		ccm::ext::batch::fmod(x, y, result, 3);
		if (result[0] != T(-1) || result[1] != 0 || result[2] != 1)
		{
			return false;
		}

		ccm::ext::batch::remainder(x, y, result, 3);
		ccm::ext::batch::remquo(x, y, y, bits, 3);
		return result[0] == -1 && result[1] == 0 && result[2] == -1 && y[0] == -1 && y[1] == 0 && y[2] == -1 && bits[0] == -2 && bits[1] == 3 && bits[2] == 4;
	}

	static_assert(compile_time_remainders<float>());
	static_assert(compile_time_remainders<double>());
	static_assert(compile_time_remainders<long double>());

	template <typename T>
	void check_values()
	{
		using L				 = std::numeric_limits<T>;
		constexpr T sentinel = T(-123);
		constexpr std::size_t n{43};

		std::array<T, n> x{}, y{};

		for (std::size_t i = 0; i < n; ++i)
		{
			const int twice = 2 * static_cast<int>(i);
			x[i]			= static_cast<T>(i % 2 == 0 ? twice - 17 : 13 - twice);
			y[i]			= static_cast<T>(i % 4 < 2 ? 2 : -2);
		}

		x[9]  = -T(0);
		x[10] = L::denorm_min();
		y[12] = -L::infinity();
		x[14] = L::max();
		y[14] = T(-1);
		x[17] = T(-8);
		x[23] = T(-42);
		x[32] = L::quiet_NaN();

		for (std::size_t total = 0; total <= n - 2; ++total)
		{
			auto a = x, b = y;
			std::array<T, n> result{};
			result.fill(sentinel);
			std::array<int, n> q{};
			q.fill(-123);

			ccm::ext::batch::fmod(a.data() + 1, b.data() + 1, result.data() + 1, total);
			ccm::ext::batch::remainder(a.data() + 1, b.data() + 1, b.data() + 1, total);
			ccm::ext::batch::remquo(a.data() + 1, y.data() + 1, a.data() + 1, q.data() + 1, total);

			for (std::size_t j = 0; j < n; ++j)
			{
				if (j == 0 || j > total)
				{
					EXPECT_EQ(result[j], sentinel);
					EXPECT_EQ(q[j], -123);
					EXPECT_TRUE(a[j] == x[j] || (ccm::isnan(a[j]) && ccm::isnan(x[j])));
					EXPECT_EQ(b[j], y[j]);
					continue;
				}

				int low{};
				auto same = [](T left, T right)
				{
					return (left == right && ccm::signbit(left) == ccm::signbit(right)) || (ccm::isnan(left) && ccm::isnan(right));
				};

				EXPECT_TRUE(same(result[j], ccm::fmod(x[j], y[j])));
				EXPECT_TRUE(same(b[j], ccm::remainder(x[j], y[j])));
				EXPECT_TRUE(same(a[j], ccm::remquo(x[j], y[j], &low)));
				EXPECT_EQ(q[j], low);
			}
		}
	}

	template <class T>
	void check_reporting()
	{
		std::fenv_t saved{};
		ASSERT_EQ(std::fegetenv(&saved), 0);
		const int old = errno;
		using L		  = std::numeric_limits<T>;
		std::array<T, 25> x{}, y{}, out{};
		x.fill(T(1));
		y.fill(T(0.1));
		x[12] = L::infinity();
		y[13] = T(0);

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			EXPECT_EQ(std::fesetround(mode), 0);
			std::feclearexcept(FE_ALL_EXCEPT);
			errno = EILSEQ;

			for (unsigned j = 0; j < x.size(); ++j)
			{
				[[maybe_unused]] volatile T residue = ccm::fmod(x[j], y[j]);
			}

			const int expected_error = errno;
			const int expected_flags = std::fetestexcept(FE_ALL_EXCEPT);
			std::feclearexcept(FE_ALL_EXCEPT);
			errno = EILSEQ;
			ccm::ext::batch::fmod(x.data(), y.data(), out.data(), out.size());
			const int observed_error = errno;
			const int flags			 = std::fetestexcept(FE_ALL_EXCEPT);
			EXPECT_EQ(expected_error, observed_error);
			EXPECT_EQ(expected_flags, flags);
			EXPECT_EQ(std::fegetround(), mode);
			EXPECT_TRUE(ccm::isnan(out[12]));
			EXPECT_TRUE(ccm::isnan(out[13]));
			EXPECT_EQ(out.back(), ccm::fmod(x.back(), y.back()));
		}

		std::fesetenv(&saved);
		errno = old;
	}
} // namespace

TEST(CcmathBatchRemainder, AllLengths)
{
	check_values<float>();
	check_values<double>();
	check_values<long double>();
}

TEST(CcmathBatchRemainder, PreserveEnvironment)
{
	check_reporting<float>();
	check_reporting<double>();
}
