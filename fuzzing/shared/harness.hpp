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

#include "ccmath/__internal/config/compiler/apple_clang.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/ccmath.hpp"
#include "input.hpp"
#include "oracle/references.hpp"
#include "oracle/softfloat_reference.hpp"

#include <cfenv>
#include <cmath>
#include <cstdint> // IWYU pragma: keep
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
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

	template <typename T>
	void write_value(T value)
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			if (std::isnan(value))
			{
				std::cerr << (std::signbit(value) ? "-nan" : "nan");
				return;
			}
		}

		std::cerr << value;
	}

	template <typename T, typename R>
	[[noreturn]] void report_failure(std::string_view name, R actual, std::optional<R> expected, T x, T y = {}, T z = {}, int exponent = 0, R mpfr = {},
									 test::oracle::Reference<R> independent = {})
	{
		std::cerr << "CCMATH_FAILURE " << name << " precision=" << std::numeric_limits<T>::digits << std::hexfloat << " x=" << x << " y=" << y << " z=" << z
				  << " exponent=" << exponent << " actual=";
		write_value(actual);
		std::cerr << " expected=";
		if (expected)
		{
			write_value(*expected);
		}
		else
		{
			std::cerr << "unresolved";
		}

		if (!independent.source.empty())
		{
			std::cerr << " MPFR=" << mpfr << ' ' << independent.source << '=' << independent.value;
		}

		std::cerr << '\n';
		std::abort();
	}

	template <typename T, typename R>
	void check_exact(std::string_view name, R actual, R expected, T x, T y = {})
	{
		if (actual != expected)
		{
			report_failure(name, actual, std::optional{expected}, x, y);
		}
	}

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
	void check_numeric(std::string_view name, T actual, T x, T y = {}, T z = {}, int exponent = 0, std::int64_t max_ulp = kMaxAllowedUlp,
					   std::string_view operation = {})
	{
		const T mpfr		   = test::oracle::mpfr_reference(name, x, y, z, FE_TONEAREST, exponent);
		const auto independent = test::oracle::independent_reference(name, x, y, z, FE_TONEAREST, exponent);
		const auto vote		   = test::oracle::compare_references(name, actual, mpfr, independent, x, y, z);
		if (!vote.expected || !matches_floating(actual, *vote.expected, max_ulp))
		{
			report_failure(operation.empty() ? name : operation, actual, vote.expected, x, y, z, exponent, mpfr, independent);
		}

		if (((name == "log" || name == "log2" || name == "log10") && x < 0) || (name == "log1p" && x < -1))
		{
#if defined(CCMATH_COMPILER_APPLE_CLANG) && !defined(CCM_CONFIG_DETERMINISTIC)
			const bool negative = name != "log2";
#else
			constexpr bool negative = true;
#endif

			if (!std::isnan(actual) || std::signbit(actual) != negative)
			{
				const T nan = std::numeric_limits<T>::quiet_NaN();
				report_failure(name, actual, std::optional{negative ? -nan : nan}, x);
			}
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

		const test::oracle::Reference<To> independent{test::oracle::softfloat_convert(x, FE_TONEAREST), "SoftFloat"};
		const auto vote = test::oracle::compare_references("cast", actual, mpfr, independent, static_cast<To>(x));
		if (!vote.expected || !values_equal(actual, *vote.expected))
		{
			report_failure(std::is_same_v<To, float> ? "cast.float" : "cast.double", actual, vote.expected, x, From{}, From{}, 0, mpfr, independent);
		}
	}

	template <typename T>
	void check_remquo(T x, T y)
	{
		int quotient{};
		const T remainder = ccm::remquo(x, y, &quotient);
		check_numeric("remainder", remainder, x, y, T{}, 0, 0, "remquo.remainder");

		if (!std::isnan(remainder))
		{
			int expected{};
			std::remquo(x, y, &expected);
			check_exact("remquo.quotient", quotient & 7, expected & 7, x, y);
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
			check_exact("frexp.exponent", exponent, expected, x);
		}
	}

	template <typename T>
	void check_modf(T x)
	{
		T integral{};
		check_numeric("modf", ccm::modf(x, &integral), x);
		check_numeric("trunc", integral, x, T{}, T{}, 0, 0, "modf.integral");
	}

} // namespace ccm::fuzz
