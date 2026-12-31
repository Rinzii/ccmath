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
 * \file ccmath/math/expo/exp2.hpp
 * \ingroup expo
 * \brief Powers of two.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__exp2/kernel.hpp"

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
	 * \brief Raises two to a real exponent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param num Exponent.
	 * \return Two raised to num.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr T exp2(T num)
	{
		return _internal::gen::exp2_gen(num);
	}

	/**
	 * \brief Raises two to an integer exponent converted to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer exponent.
	 * \return Two raised to num as a double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double exp2(Integer num)
	{
		return ccm::exp2<double>(static_cast<double>(num));
	}

	/**
	 * \brief Single-precision form of ccm::exp2.
	 * \param num Exponent.
	 * \return Two raised to num as a float.
	 */
	constexpr float exp2f(float num)
	{
		return ccm::exp2<float>(num);
	}

	/**
	 * \brief Long double form of ccm::exp2.
	 * \param num Exponent.
	 * \return Two raised to num as a long double.
	 */
	constexpr long double exp2l(long double num)
	{
		return ccm::exp2<long double>(num);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif
