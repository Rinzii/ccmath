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

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/ccmath.hpp"
#include "input.hpp"
#include "oracle/references.hpp"
#include "oracle/softfloat_reference.hpp"

#include <cfenv>
#include <cmath>
#include <cstdint> // IWYU pragma: keep
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>
#include <type_traits>

namespace ccm::fuzz
{
	inline constexpr std::int64_t kMaxAllowedUlp = 4;

	// Differential fuzzing runs under the default round-to-nearest mode. Cycling the FPU
	// rounding mode around the kernels is deliberately not done: ccmath is header-only and
	// compiled without FENV_ACCESS (forbidden as unportable), so already-folded constants in
	// the inlined kernels do not honor a dynamically set mode, which makes such a comparison
	// nondeterministic and build-context dependent. Directed-mode correctness is covered by
	// the dedicated all-modes unit tests instead.

#define FUZZ_CHECK(cond)                                                                                                                                       \
	do                                                                                                                                                         \
	{                                                                                                                                                          \
		if (!(cond))                                                                                                                                           \
		{                                                                                                                                                      \
			std::fprintf(stderr, "FUZZ_CHECK failed: %s\n", #cond);                                                                                            \
			std::abort();                                                                                                                                      \
		}                                                                                                                                                      \
	} while (0)

	template <typename T>
	std::int64_t ulp_difference(T a, T b)
	{
		static_assert(std::is_floating_point_v<T>, "T must be floating-point");

		using namespace ccm::_internal::support::fp;
		using fp_bits_t = FPBits<T>;

		fp_bits_t fp_a(a);
		fp_bits_t fp_b(b);

		if (fp_a.is_nan() && fp_b.is_nan())
		{
			return 0;
		}
		if (fp_a.is_nan() || fp_b.is_nan())
		{
			return std::numeric_limits<std::int64_t>::max();
		}
		if (fp_a.is_inf() && fp_b.is_inf())
		{
			if (fp_a.sign() == fp_b.sign())
			{
				return 0;
			}
			return std::numeric_limits<std::int64_t>::max();
		}
		if (fp_a.is_inf() || fp_b.is_inf())
		{
			return std::numeric_limits<std::int64_t>::max();
		}

		using uint_type			= typename fp_bits_t::storage_type;
		const auto ordered_bits = [](fp_bits_t bits)
		{
			const uint_type magnitude = bits.magnitude_rank();
			return bits.is_neg() ? fp_bits_t::sign_mask - magnitude : fp_bits_t::sign_mask + magnitude;
		};

		uint_type const a_bits = ordered_bits(fp_a);
		uint_type const b_bits = ordered_bits(fp_b);
		uint_type const diff   = (a_bits > b_bits) ? a_bits - b_bits : b_bits - a_bits;
		if (diff > static_cast<uint_type>(std::numeric_limits<std::int64_t>::max()))
		{
			return std::numeric_limits<std::int64_t>::max();
		}
		return static_cast<std::int64_t>(diff);
	}

	template <typename T>
	bool values_equal(T a, T b)
	{
		using fp_bits_t = ccm::_internal::support::fp::FPBits<T>;

		fp_bits_t fp_a(a);
		fp_bits_t fp_b(b);

		if (fp_a.is_nan() || fp_b.is_nan())
		{
			return fp_a.is_nan() && fp_b.is_nan();
		}

		return fp_a.uintval() == fp_b.uintval();
	}

	template <typename T>
	bool matches_floating(T actual, T expected, std::int64_t max_ulp)
	{
		if (!std::isfinite(actual) || !std::isfinite(expected) || (actual == 0 && expected == 0))
		{
			return test::oracle::same_value(actual, expected);
		}

		return ulp_difference(actual, expected) <= max_ulp;
	}

	template <typename T>
	void check_numeric(std::string_view name, T actual, T x, T y = {}, T z = {}, int exponent = 0, std::int64_t max_ulp = kMaxAllowedUlp)
	{
		const T mpfr		   = test::oracle::mpfr_reference(name, x, y, z, FE_TONEAREST, exponent);
		const auto independent = test::oracle::independent_reference(name, x, y, z, FE_TONEAREST, exponent);
		const auto vote		   = test::oracle::compare_references(name, actual, mpfr, independent, x, y, z);
		FUZZ_CHECK(vote.expected.has_value());
		if (!matches_floating(actual, *vote.expected, max_ulp))
		{
			std::cerr << name << std::hexfloat << " x=" << x << " y=" << y << " z=" << z << " exponent=" << exponent << " actual=" << actual << " MPFR=" << mpfr
					  << ' ' << independent.source << '=' << independent.value << '\n';
			std::abort();
		}

		if (((name == "log" || name == "log2" || name == "log10") && x < 0) || (name == "log1p" && x < -1))
		{
			FUZZ_CHECK(std::isnan(actual) && std::signbit(actual));
		}
	}

	template <typename To, typename From>
	void check_conversion(From x, To actual)
	{
		mpfr_t source;
		mpfr_init2(source, std::numeric_limits<From>::digits);
		test::oracle::mpfr_set_scalar(source, x);
		const To mpfr = test::oracle::mpfr_get_scalar<To>(source, MPFR_RNDN);
		mpfr_clear(source);

		const To independent = test::oracle::softfloat_convert(x, FE_TONEAREST);
		const auto vote		 = test::oracle::compare_references("cast", actual, mpfr, {independent, "SoftFloat"}, static_cast<To>(x));
		FUZZ_CHECK(vote.expected.has_value() && values_equal(actual, *vote.expected));
	}

	template <typename T, typename CcmFn, typename StdFn>
	void fuzz_binary_exact_int(T x, T y, CcmFn && ccm_fn, StdFn && std_fn)
	{
		FUZZ_CHECK(ccm_fn(x, y) == std_fn(x, y));
	}

	template <typename T>
	void check_remquo(T x, T y)
	{
		int quotient{};
		const T remainder = ccm::remquo(x, y, &quotient);
		check_numeric("remainder", remainder, x, y, T{}, 0, 0);

		if (!std::isnan(remainder))
		{
			int expected{};
			std::remquo(x, y, &expected);
			FUZZ_CHECK((quotient & 7) == (expected & 7));
		}
	}

	template <typename T>
	void check_frexp(T x)
	{
		int exponent{};
		check_numeric("frexp", ccm::frexp(x, exponent), x);
		if (std::isfinite(x))
		{
			int expected{};
			std::frexp(x, &expected);
			FUZZ_CHECK(exponent == expected);
		}
	}

	template <typename T>
	void check_modf(T x)
	{
		T integral{};
		check_numeric("modf", ccm::modf(x, &integral), x);
		check_numeric("trunc", integral, x, T{}, T{}, 0, 0);
	}

} // namespace ccm::fuzz
