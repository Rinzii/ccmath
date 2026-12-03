/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "ccmath/math/basic/__nan/nan_double_impl.hpp"
#include "ccmath/math/basic/__nan/nan_float_impl.hpp"
#include "ccmath/math/basic/__nan/nan_ldouble_impl.hpp"

namespace ccm
{

	/**
	 * \brief not-a-number (NaN) function
	 * \param arg Narrow character string identifying the contents of a NaN
	 * \return The quiet NaN value that corresponds to the identifying string arg or zero if the implementation does not support quiet NaNs.
	 */
	constexpr double nan(const char * arg) noexcept
	{
		return _internal::impl::nan_double_impl(arg);
	}

	/**
	 * \brief not-a-number (NaN) function
	 * \param arg Narrow character string identifying the contents of a NaN
	 * \return The quiet NaN value that corresponds to the identifying string arg or zero if the implementation does not support quiet NaNs.
	 */
	constexpr float nanf(const char * arg) noexcept
	{
		return _internal::impl::nan_float_impl(arg);
	}

	/**
	 * \brief not-a-number (NaN) function
	 * \param arg Narrow character string identifying the contents of a NaN
	 * \return The quiet NaN value that corresponds to the identifying string arg or zero if the implementation does not support quiet NaNs.
	 * \note This function is not yet supported for long double and can only return either 0.0 or a quiet NaN based on if quiet NaNs are supported.
	 */
	constexpr long double nanl(const char * arg) noexcept
	{
#if defined(CCM_TYPES_LONG_DOUBLE_IS_FLOAT64)
		// ReSharper disable once CppRedundantCastExpression
		return static_cast<long double>(nan(arg));
#else
		return _internal::impl::nan_ldouble_impl(arg);
#endif
	}

} // namespace ccm
