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
 * \file ccmath/math/expo/logaddexp.hpp
 * \ingroup expo
 * \brief Natural logarithms of sums of exponentials.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__logaddexp/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup expo
	 * \{
	 */

	/**
	 * \brief Computes the natural logarithm of the sum of two exponentials.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param x Logarithm of the first weight.
	 * \param y Logarithm of the second weight.
	 * \return The natural logarithm of the combined weight.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T logaddexp(T x, T y) noexcept
	{
		return _internal::gen::logaddexp_gen(x, y);
	}

	/**
	 * \brief Computes the natural logarithm of the sum of two exponentials after conversion to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of x.
	 * \tparam Arithmetic2 Arithmetic type of y.
	 * \param x Logarithm of the first weight.
	 * \param y Logarithm of the second weight.
	 * \return The natural logarithm of the combined weight in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, typename = _internal::support::enable_if_mixed_arithmetic_t<Arithmetic1, Arithmetic2>>
	constexpr auto logaddexp(Arithmetic1 x, Arithmetic2 y) noexcept
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::logaddexp(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \}
	 */

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T logaddexp(T x, T y) noexcept
	{
		return ccm::logaddexp<T>(x, y);
	}
#endif

CCM_END_NAMESPACE
