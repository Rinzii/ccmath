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
 * \file ccmath/math/expo/exp.hpp
 * \ingroup expo
 * \brief Natural exponentials.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__exp/kernel.hpp"

#if defined(_MSC_VER) && !defined(__clang__)
	#include "../../__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"

CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Raises e to a real exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Exponent.
	 * \return e raised to num.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T exp(T num)
	{
		return _internal::gen::exp_gen(num);
	}

	/**
	 * \brief Computes the natural exponential after converting an integer to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer exponent.
	 * \return e raised to num as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double exp(Integer num)
	{
		return ccm::exp<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::exp.
	 * \param num Exponent.
	 * \return e raised to num as a float.
	 */
	constexpr float expf(float num)
	{
		return ccm::exp<float>(num);
	}

	/**
	 * \brief Long double form of ccm::exp.
	 * \param num Exponent.
	 * \return e raised to num as a long double.
	 */
	constexpr long double expl(long double num)
	{
		return ccm::exp<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif
