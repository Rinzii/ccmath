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
 * \file ccmath/math/fmanip/copysign.hpp
 * \ingroup fmanip
 * \brief Sign transfer for floating-point values and integers.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__copysign/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Copies the sign of one floating-point value to another.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T copysign(T mag, T sgn)
	{
		return _internal::gen::copysign_gen(mag, sgn);
	}

	/**
	 * \brief Copies the sign after converting both arguments to a common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, typename = _internal::support::enable_if_mixed_arithmetic_t<Arithmetic1, Arithmetic2>>
	constexpr auto copysign(Arithmetic1 mag, Arithmetic2 sgn)
	{
		using result_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::copysign(_internal::support::cmath_promote<result_type>(mag), _internal::support::cmath_promote<result_type>(sgn));
	}

	/**
	 * \brief Single-precision form of ccm::copysign.
	 */
	constexpr float copysignf(float mag, float sgn)
	{
		return ccm::copysign<float>(mag, sgn);
	}

	/**
	 * \brief Long double form of ccm::copysign.
	 */
	constexpr long double copysignl(long double mag, long double sgn)
	{
		return ccm::copysign<long double>(mag, sgn);
	}

	/**
	 * \}
	 */

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T copysign(T mag, T sgn)
	{
		return ccm::copysign<T>(mag, sgn);
	}
#endif

CCM_END_NAMESPACE
