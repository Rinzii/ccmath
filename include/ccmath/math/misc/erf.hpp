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
 * \file ccmath/math/misc/erf.hpp
 * \ingroup misc
 * \brief The error function.
 */
#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/math/misc/erf_impl.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup misc
	 * \{
	 */

	/**
	 * \brief Evaluates the error function.
	 * \param x Argument of the error function.
	 * \return The signed integral of 2 exp(-t*t) / sqrt(pi) from zero to x.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T erf(T x) noexcept
	{
		return _internal::impl::gaussian::evaluate<false>(x);
	}

	/**
	 * \brief Evaluates the error function after conversion to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double erf(Integer x) noexcept
	{
		return ccm::erf(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::erf.
	 */
	constexpr float erff(float x) noexcept
	{
		return ccm::erf(x);
	}

	/**
	 * \brief Long double form of ccm::erf.
	 */
	constexpr long double erfl(long double x) noexcept
	{
		return ccm::erf(x);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
