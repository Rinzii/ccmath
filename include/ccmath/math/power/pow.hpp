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
 * \file ccmath/math/power/pow.hpp
 * \ingroup power
 * \brief Real powers for floating-point and integer arguments.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/predef/attributes/always_inline.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__pow/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup power
	 * \{
	 */

	/**
	 * \brief Raises a floating-point base to a real exponent.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param base Base of the power.
	 * \param exp Exponent of the power.
	 * \return The value of base raised to exp, or NaN if base is finite and negative and exp is finite and nonintegral.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	CCM_ALWAYS_INLINE constexpr T pow(T base, T exp)
	{
		return _internal::gen::pow_gen(base, exp);
	}

	/**
	 * \brief Computes a power after converting both arguments to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the base.
	 * \tparam Arithmetic2 Arithmetic type of the exponent.
	 * \param base Integer or floating-point base.
	 * \param exp Integer or floating-point exponent.
	 * \return The power in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, typename = _internal::support::enable_if_mixed_arithmetic_t<Arithmetic1, Arithmetic2>>
	constexpr auto pow(Arithmetic1 base, Arithmetic2 exp)
	{
		using result_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::pow<result_type>(_internal::support::cmath_promote<result_type>(base), _internal::support::cmath_promote<result_type>(exp));
	}

	/**
	 * \brief Single-precision form of ccm::pow.
	 * \param base Base of the power.
	 * \param exp Exponent of the power.
	 * \return The value of base raised to exp as a float.
	 */
	constexpr float powf(float base, float exp)
	{
		return ccm::pow<float>(base, exp);
	}

	/**
	 * \brief Long double form of ccm::pow.
	 * \param base Base of the power.
	 * \param exp Exponent of the power.
	 * \return The value of base raised to exp as a long double.
	 *
	 * \note When \c CCM_CONFIG_DETERMINISTIC is defined, both arguments are converted to double before evaluation.
	 */
	constexpr long double powl(long double base, long double exp)
	{
		return ccm::pow<long double>(base, exp);
	}

	/**
	 * \}
	 */

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T pow(T base, T exp)
	{
		return ccm::pow<T>(base, exp);
	}
#endif

CCM_END_NAMESPACE
