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
 * \file ccmath/math/misc/erfc.hpp
 * \ingroup misc
 * \brief The complementary error function.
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
	 * \brief Evaluates the complementary error function directly in its positive tail.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T erfc(T x) noexcept
	{
		return _internal::impl::gaussian::evaluate<true>(x);
	}

	/**
	 * \brief Evaluates the complementary error function after conversion to double.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double erfc(Integer x) noexcept
	{
		return ccm::erfc(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::erfc.
	 */
	constexpr float erfcf(float x) noexcept
	{
		return ccm::erfc(x);
	}

	/**
	 * \brief Long double form of ccm::erfc.
	 */
	constexpr long double erfcl(long double x) noexcept
	{
		return ccm::erfc(x);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
