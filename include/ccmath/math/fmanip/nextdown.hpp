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
 * \file ccmath/math/fmanip/nextdown.hpp
 * \ingroup fmanip
 * \brief Adjacent floating-point values toward negative infinity.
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
	 * \brief Steps toward negative infinity.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T nextdown(T x) noexcept
	{
		if (_internal::support::is_constant_evaluated())
		{
			return _internal::gen::nextafter_gen<false>(x, -_internal::cpp::numeric_limits<T>::infinity());
		}

		return _internal::rt::nextafter_rt<false>(x, -_internal::cpp::numeric_limits<T>::infinity());
	}

	/**
	 * \brief Converts an integer to double and steps toward negative infinity.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double nextdown(Integer x) noexcept
	{
		return nextdown(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::nextdown.
	 */
	constexpr float nextdownf(float x) noexcept
	{
		return ccm::nextdown<float>(x);
	}

	/**
	 * \brief Long double form of ccm::nextdown.
	 */
	constexpr long double nextdownl(long double x) noexcept
	{
		return ccm::nextdown<long double>(x);
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
