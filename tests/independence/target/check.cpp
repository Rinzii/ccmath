// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <ccmath/ext/batch.hpp>
#include <ccmath/math/power/sqrt.hpp>

#if defined(__i386__) && defined(__GNUC__) && !defined(__clang__) && !defined(__SSE2_MATH__) &&                                                                \
	(defined(CCMATH_EXPECT_AVX2) || defined(CCMATH_EXPECT_SSE2) || defined(CCMATH_EXPECT_RUNTIME))
	#error "Expected SSE2 scalar arithmetic on 32-bit GCC"
#endif

#if defined(CCMATH_EXPECT_DEFAULT) || defined(CCMATH_EXPECT_CALLER_AVX2)
	#if defined(CCMATH_TARGET_AVX2) || defined(CCMATH_TARGET_SSE2) || defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION)
		#error "The default target must inherit the consumer CPU settings"
	#endif
	#if defined(CCMATH_EXPECT_CALLER_AVX2) && !defined(__AVX2__)
		#error "The default target changed the consumer AVX2 setting"
	#endif
#elif defined(CCMATH_EXPECT_AVX2)
	#if !defined(__AVX2__) || defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION)
		#error "Expected a static AVX2 target"
	#endif
#elif defined(CCMATH_EXPECT_RUNTIME)
	#if defined(__AVX2__) || !defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION)
		#error "CPU detection must use a baseline target"
	#endif
#elif defined(CCMATH_EXPECT_SSE2)
	#if defined(__AVX2__) || defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION)
		#error "The SSE2 compatibility target cannot require AVX2 or CPU detection"
	#endif
#endif

int main()
{
	volatile double input = 9.0;
	double x[8]{}, y[8]{}, out[8]{};

	for (int j = 0; j < 8; ++j)
	{
		x[j] = ccm::sqrt(input);
		y[j] = 2.;
	}

	ccm::ext::batch::sqrt(x, out, 8);

	for (double r : out)
	{
		if (r != ccm::sqrt(3.))
		{
			return 2;
		}
	}

	ccm::ext::batch::fmod(x, y, out, 8);

	for (double r : out)
	{
		if (r != 1.)
		{
			return 1;
		}
	}

	return 0;
}
