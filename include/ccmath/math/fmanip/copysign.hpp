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

#include "ccmath/__internal/support/cmath_result.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/fmanip/__copysign/builtin.hpp"
#include "ccmath/math/fmanip/__copysign/kernel.hpp"
#include "ccmath/math/fmanip/__copysign/policy.hpp"

#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup fmanip
	 * \{
	 */

	/**
	 * \brief Copies the sign of one floating-point value to another.
	 * \tparam T Floating-point type of both arguments and the result.
	 * \param mag Value that supplies the magnitude.
	 * \param sgn Value that supplies the sign.
	 * \return The magnitude of mag with the sign of sgn.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T copysign(T mag, T sgn)
	{
		if constexpr (_internal::builtin::has_constexpr_copysign<T>)
		{
			return _internal::builtin::copysign_ct(mag, sgn);
		}
		else
		{
			if (!_internal::support::is_constant_evaluated())
			{
				return _internal::rt::copysign_rt(mag, sgn);
			}

			return _internal::gen::copysign_gen(mag, sgn);
		}
	}

	/**
	 * \brief Copies the sign after converting both arguments to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the magnitude.
	 * \tparam Arithmetic2 Arithmetic type of the sign source.
	 * \param mag Value that supplies the magnitude.
	 * \param sgn Value that supplies the sign.
	 * \return The magnitude of mag with the sign of sgn in the common floating-point type.
	 */
	template <typename Arithmetic1, typename Arithmetic2, _internal::support::enable_if_arithmetic_t<Arithmetic1, Arithmetic2> = true>
	constexpr auto copysign(Arithmetic1 mag, Arithmetic2 sgn) -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using result_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::copysign(static_cast<result_type>(mag), static_cast<result_type>(sgn));
	}

	/**
	 * \brief Single-precision form of ccm::copysign.
	 * \param mag Value that supplies the magnitude.
	 * \param sgn Value that supplies the sign.
	 * \return The magnitude of mag with the sign of sgn as a float.
	 */
	constexpr float copysignf(float mag, float sgn)
	{
		return ccm::copysign<float>(mag, sgn);
	}

	/**
	 * \brief Long double form of ccm::copysign.
	 * \param mag Value that supplies the magnitude.
	 * \param sgn Value that supplies the sign.
	 * \return The magnitude of mag with the sign of sgn as a long double.
	 */
	constexpr long double copysignl(long double mag, long double sgn)
	{
		return ccm::copysign<long double>(mag, sgn);
	}

	/**
	 * \}
	 */

} // namespace ccm
