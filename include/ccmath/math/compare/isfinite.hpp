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
 * \file ccmath/math/compare/isfinite.hpp
 * \ingroup compare
 * \brief Finiteness of floating-point and integer values.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/fp/fp_bits.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a value is finite.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return true for zero, subnormal, and normal values, false for infinities and NaNs.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr bool isfinite(T num)
	{
		using FPBits_t = _internal::support::fp::FPBits<T>;
		const FPBits_t num_bits(num);
		return num_bits.is_finite();
	}

	/**
	 * \brief Tests an integer for finiteness.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to test.
	 * \return true for every integer.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr bool isfinite([[maybe_unused]] Integer num)
	{
		return true; // All integers are finite
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
