// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "utils/fenv_fixture.hpp"
#include "utils/fp_matcher.hpp"
#include "utils/test_runtime.hpp"

#include <gtest/gtest.h>

#include <ccmath/math/basic/max.hpp>
#include <ccmath/math/basic/min.hpp>
#include <ccmath/math/compare/isgreater.hpp>
#include <ccmath/math/compare/isgreaterequal.hpp>
#include <ccmath/math/compare/isless.hpp>
#include <ccmath/math/compare/islessequal.hpp>
#include <ccmath/math/compare/islessgreater.hpp>
#include <ccmath/math/compare/isunordered.hpp>

#include <cerrno>
#include <cfenv>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <type_traits>

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
	#include <emmintrin.h>
	#define CCM_TEST_ORDER_MXCSR
#endif

namespace
{
	enum Operation
	{
		Greater,
		GreaterEqual,
		Less,
		LessEqual,
		Different,
		Unordered,
		Maximum,
		Minimum
	};

	// Vectorization can turn a quiet scalar comparison into a signaling one.
	template <Operation Op, class T>
#if defined(_MSC_VER)
	__declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
	__attribute__((noinline))
#endif
	void compare_loop(const T * a, const T * b, T * out, unsigned count)
	{
		for (unsigned i = 0; i < count; ++i)
		{
			if constexpr (Op == Greater)
			{
				out[i] = T(ccm::isgreater(a[i], b[i]));
			}

			if constexpr (Op == GreaterEqual)
			{
				out[i] = T(ccm::isgreaterequal(a[i], b[i]));
			}

			if constexpr (Op == Less)
			{
				out[i] = T(ccm::isless(a[i], b[i]));
			}

			if constexpr (Op == LessEqual)
			{
				out[i] = T(ccm::islessequal(a[i], b[i]));
			}

			if constexpr (Op == Different)
			{
				out[i] = T(ccm::islessgreater(a[i], b[i]));
			}

			if constexpr (Op == Unordered)
			{
				out[i] = T(ccm::isunordered(a[i], b[i]));
			}

			if constexpr (Op == Maximum)
			{
				out[i] = ccm::fmax(a[i], b[i]);
			}

			if constexpr (Op == Minimum)
			{
				out[i] = ccm::fmin(a[i], b[i]);
			}
		}
	}

	template <class T>
	void compare_encodings(bool flush)
	{
		using U			  = std::conditional_t<sizeof(T) == sizeof(std::uint32_t), std::uint32_t, std::uint64_t>;
		constexpr U sign  = U(1) << (8 * sizeof(T) - 1);
		constexpr U quiet = U(1) << (std::numeric_limits<T>::digits - 2);
		constexpr U inf	  = sign - 2 * quiet;
		constexpr U inputs[]{sign | inf,
							 sign | (inf - 1),
							 sign | (2 * quiet),
							 sign | (2 * quiet - 1),
							 sign | 1,
							 sign,
							 0,
							 1,
							 2 * quiet - 1,
							 2 * quiet,
							 inf - 1,
							 inf,
							 inf | quiet,
							 sign | (inf | quiet | 1),
							 inf + 1,
							 sign | (inf + 1)};
		constexpr unsigned n = 256;
		T a[n], b[n], out[n];
		using Run = void (*)(const T *, const T *, T *, unsigned);
		const Run loops[]{compare_loop<Greater, T>,
						  compare_loop<GreaterEqual, T>,
						  compare_loop<Less, T>,
						  compare_loop<LessEqual, T>,
						  compare_loop<Different, T>,
						  compare_loop<Unordered, T>,
						  compare_loop<Maximum, T>,
						  compare_loop<Minimum, T>};

		// A signaling NaN would hide a spurious FE_INVALID from a quiet NaN.
		for (unsigned last : {12U, 14U, 16U})
		{
			for (unsigned i = 0; i < n; ++i)
			{
				std::memcpy(a + i, inputs + ((i / 16) % last), sizeof(T));
				std::memcpy(b + i, inputs + ((i % 16) % last), sizeof(T));
			}

			for (unsigned op = 0; op < 8; ++op)
			{
				SCOPED_TRACE(::testing::Message() << "bits=" << 8 * sizeof(T) << " operation=" << op << " subset=" << last << " DAZ=" << flush);
				ASSERT_EQ(std::feclearexcept(FE_ALL_EXCEPT), 0);
				ASSERT_EQ(std::feraiseexcept(FE_DIVBYZERO), 0);
#ifdef CCM_TEST_ORDER_MXCSR
				const auto saved = _mm_getcsr();
				_mm_setcsr(flush ? saved | 0x8040U : saved & ~0x8040U);
#endif
				errno = EILSEQ;
				loops[op](a, b, out, n);
				const int code	= errno;
				const int flags = std::fetestexcept(FE_ALL_EXCEPT);
#ifdef CCM_TEST_ORDER_MXCSR
				_mm_setcsr(saved);
#endif
				int expected_flags = FE_DIVBYZERO;
#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_NO_EXCEPT)
				if (last == 16)
				{
					expected_flags |= FE_INVALID;
				}
#endif
				EXPECT_EQ(code, EILSEQ);
				EXPECT_EQ(flags, expected_flags);

				for (unsigned i = 0; i < n; ++i)
				{
					U word{};
					std::memcpy(&word, out + i, sizeof(T));
					const unsigned j = (i / 16) % last, k = (i % 16) % last;
					const bool unordered = j >= 12 || k >= 12;
					const unsigned x = j == 6 ? 5 : j, y = k == 6 ? 5 : k;
					const bool decisions[]{
						!unordered && x > y, !unordered && x >= y, !unordered && x < y, !unordered && x <= y, !unordered && x != y, unordered};
					if (op < Maximum)
					{
						const T expected = T(decisions[op]);
						U bits{};
						std::memcpy(&bits, &expected, sizeof(T));
						ASSERT_EQ(word, bits) << i;
					}
					else if (j >= 12 && k >= 12)
					{
						ASSERT_GE(word & ~sign, inf | quiet) << i;
					}
					else
					{
						const unsigned chosen = j >= 12 ? k : k >= 12 ? j : ((op == Maximum) == (j > k) ? j : k);
						ASSERT_EQ(word, inputs[chosen]) << i;
					}
				}
			}
		}
	}

	TEST(CcmathCompareTests, QuietOrderedLoops)
	{
		ccm::test::ScopedFenvEnvironment environment;
		ASSERT_TRUE(environment.active());
		const auto saved = errno;
		ccm::test::ForEachRoundingMode(
			[](int)
			{
				compare_encodings<float>(false);
				compare_encodings<double>(false);
#ifdef CCM_TEST_ORDER_MXCSR
				compare_encodings<float>(true);
				compare_encodings<double>(true);
#endif
			});
		errno = saved;
	}

	TEST(CcmathCompareTests, MixedSignedZeros)
	{
		static_assert(!ccm::isgreater(0.0F, 0.0));
		static_assert(!ccm::isless(-0.0F, 0));

		using ccm::test::runtime_value;
		ccm::test::ExpectFpEq(ccm::fmin(runtime_value(0.0F), 1.0), 0.0);
		ccm::test::ExpectFpEq(ccm::fmin(runtime_value(-0.0F), 1), -0.0);
		ccm::test::ExpectFpEq(ccm::fmin(runtime_value(-0.0), 1.0L), -0.0L);
	}

	TEST(CcmathCompareTests, MixedSubnormals)
	{
		ccm::test::ScopedFenvEnvironment environment;
		ASSERT_TRUE(environment.active());
		static_assert(ccm::isgreater(std::numeric_limits<float>::denorm_min(), 0.0));

#ifdef CCM_TEST_ORDER_MXCSR
		constexpr bool flush_modes[]{false, true};
#else
		constexpr bool flush_modes[]{false};
#endif
		for (bool flush : flush_modes)
		{
			SCOPED_TRACE(::testing::Message() << "DAZ and FTZ=" << flush);
			volatile float tiny		= std::numeric_limits<float>::denorm_min();
			volatile float negative = -std::numeric_limits<float>::denorm_min();
			volatile double zero	= 0;
			ASSERT_EQ(std::feclearexcept(FE_ALL_EXCEPT), 0);
#ifdef CCM_TEST_ORDER_MXCSR
			const auto saved = _mm_getcsr();
			if (flush)
			{
				_mm_setcsr(saved | 0x8040U);
			}
#endif

			volatile bool positive = ccm::isgreater(tiny, zero);
			volatile bool below	   = ccm::isless(negative, zero);
			volatile bool unequal  = ccm::islessgreater(zero, tiny);
			volatile double lo	   = ccm::fmin(negative, zero);
			volatile double hi	   = ccm::fmax(zero, tiny);
			const int flags		   = std::fetestexcept(FE_ALL_EXCEPT);
#ifdef CCM_TEST_ORDER_MXCSR
			_mm_setcsr(saved);
#endif
			EXPECT_TRUE(positive);
			EXPECT_TRUE(below);
			EXPECT_TRUE(unequal);
			EXPECT_EQ(lo, -0x1p-149);
			EXPECT_EQ(hi, 0x1p-149);
			EXPECT_EQ(flags, 0);
		}
	}

	static_assert(!ccm::islessgreater(0.0, -0.0));
	static_assert(ccm::islessequal(-0.0F, 0.0F));
	static_assert(ccm::isgreater(std::numeric_limits<double>::denorm_min(), -0.0));
	static_assert(ccm::isless(-std::numeric_limits<float>::denorm_min(), 0.0F));
	static_assert(!ccm::isgreaterequal(std::numeric_limits<double>::quiet_NaN(), 0.0));
	static_assert(ccm::isunordered(0.0, std::numeric_limits<double>::signaling_NaN()));
} // namespace
