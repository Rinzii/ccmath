/*
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../config/abi.hpp"

#include <stdint.h>

#include <cfloat>
#include <climits>
#include <limits>

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace cpp
	{
		template <typename T>
		struct numeric_limits : std::numeric_limits<T>
		{};

		template <typename T>
		struct numeric_limits<const T> : numeric_limits<T>
		{};

		template <typename T>
		struct numeric_limits<volatile T> : numeric_limits<T>
		{};

		template <typename T>
		struct numeric_limits<const volatile T> : numeric_limits<T>
		{};

		namespace detail
		{
			[[nodiscard]] constexpr int digit_count(::uintmax_t bits) noexcept
			{
				int width = 0;
				while (bits != 0)
				{
					++width;
					bits >>= 1;
				}

				return width;
			}

			template <typename T, T Low, T High>
			struct IntegerLimits
			{
				static constexpr int digits = digit_count(High);

				[[nodiscard]] static constexpr T min() noexcept
				{
					return Low;
				}

				[[nodiscard]] static constexpr T max() noexcept
				{
					return High;
				}
			};

			template <typename T>
			struct FloatProperties
			{
				int precision;
				int min_exponent;
				int max_exponent;
				T lower;
				T upper;
				T epsilon;
			};

			inline constexpr FloatProperties<float> float_properties{FLT_MANT_DIG, FLT_MIN_EXP, FLT_MAX_EXP, FLT_MIN, FLT_MAX, FLT_EPSILON};
			inline constexpr FloatProperties<double> double_properties{DBL_MANT_DIG, DBL_MIN_EXP, DBL_MAX_EXP, DBL_MIN, DBL_MAX, DBL_EPSILON};
			inline constexpr FloatProperties<long double> long_double_properties{LDBL_MANT_DIG, LDBL_MIN_EXP, LDBL_MAX_EXP, LDBL_MIN, LDBL_MAX, LDBL_EPSILON};

			template <typename T, const FloatProperties<T> & Properties>
			struct FloatLimits : std::numeric_limits<T>
			{
				static constexpr int digits		  = Properties.precision;
				static constexpr int min_exponent = Properties.min_exponent;
				static constexpr int max_exponent = Properties.max_exponent;

				[[nodiscard]] static constexpr T min() noexcept
				{
					return Properties.lower;
				}

				[[nodiscard]] static constexpr T max() noexcept
				{
					return Properties.upper;
				}

				[[nodiscard]] static constexpr T epsilon() noexcept
				{
					return Properties.epsilon;
				}
			};
		} // namespace detail

		template <>
		struct numeric_limits<float> : detail::FloatLimits<float, detail::float_properties>
		{};

		template <>
		struct numeric_limits<double> : detail::FloatLimits<double, detail::double_properties>
		{};

		template <>
		struct numeric_limits<long double> : detail::FloatLimits<long double, detail::long_double_properties>
		{};

		template <>
		struct numeric_limits<bool> : detail::IntegerLimits<bool, false, true>
		{};

		template <>
		struct numeric_limits<char> : detail::IntegerLimits<char, CHAR_MIN, CHAR_MAX>
		{};

		template <>
		struct numeric_limits<signed char> : detail::IntegerLimits<signed char, SCHAR_MIN, SCHAR_MAX>
		{};

		template <>
		struct numeric_limits<unsigned char> : detail::IntegerLimits<unsigned char, 0, UCHAR_MAX>
		{};

		template <>
		struct numeric_limits<char16_t> : detail::IntegerLimits<char16_t, 0, UINT_LEAST16_MAX>
		{};

		template <>
		struct numeric_limits<char32_t> : detail::IntegerLimits<char32_t, 0, UINT_LEAST32_MAX>
		{};

#if defined(__cpp_char8_t)
		template <>
		struct numeric_limits<char8_t> : detail::IntegerLimits<char8_t, 0, UCHAR_MAX>
		{};
#endif

		template <>
		struct numeric_limits<short> : detail::IntegerLimits<short, SHRT_MIN, SHRT_MAX>
		{};

		template <>
		struct numeric_limits<unsigned short> : detail::IntegerLimits<unsigned short, 0, USHRT_MAX>
		{};

		template <>
		struct numeric_limits<int> : detail::IntegerLimits<int, INT_MIN, INT_MAX>
		{};

		template <>
		struct numeric_limits<unsigned> : detail::IntegerLimits<unsigned, 0, UINT_MAX>
		{};

		template <>
		struct numeric_limits<long> : detail::IntegerLimits<long, LONG_MIN, LONG_MAX>
		{};

		template <>
		struct numeric_limits<unsigned long> : detail::IntegerLimits<unsigned long, 0, ULONG_MAX>
		{};

		template <>
		struct numeric_limits<long long> : detail::IntegerLimits<long long, LLONG_MIN, LLONG_MAX>
		{};

		template <>
		struct numeric_limits<unsigned long long> : detail::IntegerLimits<unsigned long long, 0, ULLONG_MAX>
		{};
	} // namespace cpp

CCM_END_INTERNAL_NAMESPACE
