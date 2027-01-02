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
 * \file ccmath/math/fmanip/nextup.hpp
 * \ingroup fmanip
 * \brief Adjacent floating-point values toward positive infinity.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/limits.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/is_constant_evaluated.hpp"
#include "__nextafter/kernel.hpp"
#include "__nextafter/policy.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Steps toward positive infinity.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Starting value.
	 * \return The least value of type T greater than x. Positive infinity is unchanged.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T nextup(T x) noexcept
	{
		if (_internal::support::is_constant_evaluated())
		{
			return _internal::gen::nextafter_gen<false>(x, _internal::cpp::numeric_limits<T>::infinity());
		}

		return _internal::rt::nextafter_rt<false>(x, _internal::cpp::numeric_limits<T>::infinity());
	}

	/**
	 * \brief Converts an integer to double and steps toward positive infinity.
	 * \tparam Integer Integer type of the input.
	 * \param x Starting value.
	 * \return The least double greater than the converted value.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double nextup(Integer x) noexcept
	{
		return ccm::nextup(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::nextup.
	 * \param x Starting value.
	 * \return The least float greater than x. Positive infinity is unchanged.
	 */
	constexpr float nextupf(float x) noexcept
	{
		return ccm::nextup<float>(x);
	}

	/**
	 * \brief Long double form of ccm::nextup.
	 * \param x Starting value.
	 * \return The least long double greater than x. Positive infinity is unchanged.
	 */
	constexpr long double nextupl(long double x) noexcept
	{
		return ccm::nextup<long double>(x);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
