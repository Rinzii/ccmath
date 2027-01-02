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
 * \file ccmath/math/hyper/tanh.hpp
 * \ingroup hyper
 * \brief Hyperbolic tangent.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/limits.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/fp/range_result.hpp"
#include "../expo/__expm1/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup hyper
	 * \{
	 */

	/**
	 * \brief Computes the hyperbolic tangent.
	 * \tparam T Floating-point type of the argument and result.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	constexpr T tanh(T x) noexcept
	{
		using Wide = _internal::cpp::common_type_t<T, double>;
		using Sign = _internal::types::Sign;
		const _internal::support::fp::FPBits<T> bits(x);
		if (bits.is_nan())
		{
			return _internal::support::fp::nan_from_inputs(x);
		}

		if (bits.is_zero())
		{
			return x;
		}

		const Wide a = bits.abs().get_val();
		if (bits.is_inf())
		{
			return bits.is_neg() ? T(-1) : T(1);
		}

		const auto toward_zero = bits.is_neg() ? Sign::POS : Sign::NEG;
		if (bits.get_exponent() < -(_internal::cpp::numeric_limits<T>::digits + 2) / 2)
		{
			return _internal::support::fp::round_with_small_correction(x, toward_zero);
		}

		if (a > (_internal::cpp::numeric_limits<T>::digits + 2) / 2)
		{
			return _internal::support::fp::round_with_small_correction(bits.is_neg() ? T(-1) : T(1), toward_zero);
		}

		if constexpr (_internal::cpp::numeric_limits<T>::digits == 53)
		{
			if (a < 0x1p-3)
			{
				// NIST DLMF 4.39.1, truncated at denominator 11 and rearranged as a correction to x.
				// https://dlmf.nist.gov/4.39.E1
				const T z			= x * x;
				const T numerator	= 3465 + z * (189 + z);
				const T denominator = 10395 + z * (4725 + z * (210 + z));
				return x - x * z * numerator / denominator;
			}
		}

		const Wide u	  = _internal::gen::expm1_gen<Wide>(2 * a);
		const Wide result = a < 1 ? u / (u + 2) : 1 - 2 / (u + 2);
		return static_cast<T>(bits.is_neg() ? -result : result);
	}

	/**
	 * \brief Computes the hyperbolic tangent after converting the argument to double.
	 * \tparam Integer Integral type of the argument.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr double tanh(Integer x) noexcept
	{
		return ccm::tanh(static_cast<double>(x));
	}

	/**
	 * \brief Single-precision form of ccm::tanh.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	constexpr float tanhf(float x) noexcept
	{
		return ccm::tanh(x);
	}

	/**
	 * \brief Long double form of ccm::tanh.
	 * \param x Any real number.
	 * \return A value between -1 and 1, inclusive.
	 */
	constexpr long double tanhl(long double x) noexcept
	{
		return ccm::tanh(x);
	}

	/**
	 * \}
	 */
CCM_END_NAMESPACE
