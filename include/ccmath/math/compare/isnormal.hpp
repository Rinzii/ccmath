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
 * \file ccmath/math/compare/isnormal.hpp
 * \ingroup compare
 * \brief Classification of normal floating-point values.
 */

#pragma once

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic/__fabs/kernel.hpp"
#include "ccmath/math/basic/__fabs/policy.hpp"
#include "ccmath/math/compare/__isinf/kernel.hpp"
#include "ccmath/math/compare/__isnan/kernel.hpp"
#include "ccmath/math/compare/__isnormal/builtin.hpp"

#include <limits>
#include <type_traits>

namespace ccm
{
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a value is normal.
	 * \tparam T Floating-point type of the argument.
	 * \param num Value to classify.
	 * \return true for finite values with magnitude at least the smallest positive normal value.
	 */
	template <typename T, std::enable_if_t<!std::is_integral_v<T>, bool> = true>
	constexpr bool isnormal(T num) noexcept
	{
		if constexpr (_internal::builtin::has_constexpr_isnormal<T>)
		{
			return _internal::builtin::isnormal_ct(num);
		}
		else
		{
			const T magnitude = _internal::support::is_constant_evaluated() ? _internal::gen::abs(num) : _internal::rt::fabs_rt(num);
			return num != static_cast<T>(0) && !_internal::gen::isnan_gen(num) && !_internal::gen::isinf_gen(num) && magnitude >= std::numeric_limits<T>::min();
		}
	}

	/**
	 * \brief Tests whether an integer is nonzero.
	 * \tparam Integer Integer type of the argument.
	 * \param num Integer to test.
	 * \return false for zero and true for every other integer.
	 */
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, bool> = true>
	constexpr bool isnormal(Integer num) noexcept
	{
		return num != static_cast<Integer>(0);
	}

	/**
	 * \}
	 */

} // namespace ccm
