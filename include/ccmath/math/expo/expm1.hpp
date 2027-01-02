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
 * \file ccmath/math/expo/expm1.hpp
 * \ingroup expo
 * \brief Natural exponentials minus one.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "__expm1/kernel.hpp"

#if defined(_MSC_VER) && !defined(__clang__)
	#include "../../__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702)
#endif

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the natural exponential minus one accurately near zero.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Exponent.
	 * \return The difference between the natural exponential of num and one.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T expm1(T num)
	{
		if (_internal::support::fp::needs_explicit_nan(num))
		{
			return _internal::support::fp::nan_from_inputs(num);
		}

		return _internal::gen::expm1_gen(num);
	}

	/**
	 * \brief Computes the natural exponential minus one after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer exponent.
	 * \return The difference between the natural exponential of num and one as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double expm1(Integer num)
	{
		return ccm::expm1<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::expm1.
	 * \param num Exponent.
	 * \return The difference between the natural exponential of num and one as a float.
	 */
	constexpr float expm1f(float num)
	{
		return ccm::expm1<float>(num);
	}

	/**
	 * \brief Long double form of ccm::expm1.
	 * \param num Exponent.
	 * \return The difference between the natural exponential of num and one as a long double.
	 */
	constexpr long double expm1l(long double num)
	{
		return ccm::expm1<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
