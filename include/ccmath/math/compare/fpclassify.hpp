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
 * \file ccmath/math/compare/fpclassify.hpp
 * \ingroup compare
 * \brief Classification by floating-point category.
 */

#pragma once

#include "ccmath/__internal/support/helpers/fpclassify_helper.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__fabs/kernel.hpp"
#include "ccmath/math/basic/__fabs/policy.hpp"
#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Identifies the floating-point category of a value.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return The platform code for zero, a subnormal, a normal value, infinity, or NaN.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr int fpclassify(T num)
	{
		if (_internal::gen::isnan_gen(num))
		{
			return _internal::support::helpers::floating_point_defines::eFP_NAN;
		}

		if (_internal::gen::isinf_gen(num))
		{
			return _internal::support::helpers::floating_point_defines::eFP_INFINITE;
		}

		if (num == static_cast<T>(0))
		{
			return _internal::support::helpers::floating_point_defines::eFP_ZERO;
		}

		const T magnitude = _internal::support::is_constant_evaluated() ? _internal::gen::abs(num) : _internal::rt::fabs_rt(num);
		if (magnitude < std::numeric_limits<T>::min() && magnitude > 0)
		{
			return _internal::support::helpers::floating_point_defines::eFP_SUBNORMAL;
		}

		return _internal::support::helpers::floating_point_defines::eFP_NORMAL;
	}

	/**
	 * \brief Classifies an integer after conversion to double.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to classify.
	 * \return The code for zero if num is zero or the code for a normal value otherwise.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr int fpclassify(Integer num)
	{
		return ccm::fpclassify(static_cast<double>(num));
	}

	/**
	 * \}
	 */

} // namespace ccm
