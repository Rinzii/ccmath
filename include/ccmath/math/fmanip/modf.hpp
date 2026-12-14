/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/math/fmanip/modf.hpp
 * \ingroup fmanip
 * \brief Integral and fractional parts of floating-point values.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__modf/builtin.hpp"
#include "ccmath/math/fmanip/__modf/modf_impl.hpp"
#include "ccmath/math/fmanip/__modf/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Splits a floating-point value into its integral and fractional parts.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Value to split.
	 * \param iptr Pointer to the value that receives the integral part.
	 * \return The fractional part of x with the sign of x.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T modf(T x, T * iptr) noexcept
	{
		if constexpr (_internal::builtin::has_constexpr_modf<T>)
		{
			return _internal::builtin::modf_ct(x, iptr);
		}
		else if (!_internal::support::is_constant_evaluated())
		{
			T integer_part{};
			const T fractional = _internal::rt::modf_rt(x, integer_part);
			*iptr			   = integer_part;
			return fractional;
		}
		else if constexpr (std::is_same_v<T, float>)
		{
			return _internal::impl::modf_impl(x, iptr);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return _internal::impl::modf_impl(x, iptr);
		}
		else
		{
			double integer_part{};
			const double fractional = _internal::impl::modf_impl(static_cast<double>(x), &integer_part);
			*iptr					= static_cast<T>(integer_part);

			return static_cast<T>(fractional);
		}
	}

	/**
	 * \brief Splits an integer after conversion to double.
	 * \tparam Integer Integer type of the argument.
	 * \param x Integer to convert.
	 * \param iptr Pointer to the double that receives the converted value.
	 * \return Zero with the sign of the converted value.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr double modf(Integer x, double * iptr) noexcept
	{
		return ccm::modf(static_cast<double>(x), iptr);
	}

	/**
	 * \brief Single-precision form of ccm::modf.
	 * \param x Value to split.
	 * \param iptr Pointer to the value that receives the integral part.
	 * \return The fractional part of x with the sign of x.
	 */
	constexpr float modff(float x, float * iptr) noexcept
	{
		return modf(x, iptr);
	}

	/**
	 * \brief Long double form of ccm::modf.
	 * \param x Value to split.
	 * \param iptr Pointer to the value that receives the integral part.
	 * \return The fractional part of x with the sign of x.
	 */
	constexpr long double modfl(long double x, long double * iptr) noexcept
	{
		return modf(x, iptr);
	}

	/**
	 * \}
	 */

} // namespace ccm
