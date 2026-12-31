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
 * \file ccmath/math/compare/isnan.hpp
 * \ingroup compare
 * \brief Detection of NaNs.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__isnan/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a value is a NaN.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return true for a NaN of either sign, false otherwise.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr bool isnan(T num) noexcept
	{
		return _internal::gen::isnan_gen(num);
	}

	/**
	 * \brief Tests an integer for NaN.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to test.
	 * \return false for every integer.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr bool isnan([[maybe_unused]] Integer num)
	{
		return false; // Integers can never be NaN.
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
