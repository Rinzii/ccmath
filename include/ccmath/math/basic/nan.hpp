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
 * \file ccmath/math/basic/nan.hpp
 * \ingroup basic
 * \brief Quiet NaNs with optional numeric payloads.
 */

#pragma once

#include "ccmath/math/basic/__nan/nan_double_impl.hpp"
#include "ccmath/math/basic/__nan/nan_float_impl.hpp"
#include "ccmath/math/basic/__nan/nan_ldouble_impl.hpp"

namespace ccm
{
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Constructs a quiet NaN of type double.
	 * \param arg Null-terminated string specifying a NaN payload.
	 * \return A quiet NaN or zero if double does not conform to IEC 60559.
	 */
	constexpr double nan(const char * arg) noexcept
	{
		return _internal::impl::nan_double_impl(arg);
	}

	/**
	 * \brief Single-precision form of ccm::nan.
	 * \param arg Null-terminated string specifying a NaN payload.
	 * \return A quiet NaN or zero if float does not conform to IEC 60559.
	 */
	constexpr float nanf(const char * arg) noexcept
	{
		return _internal::impl::nan_float_impl(arg);
	}

	/**
	 * \brief Long double form of ccm::nan.
	 * \param arg Null-terminated string specifying a NaN payload.
	 * \return A quiet NaN or zero if long double does not conform to IEC 60559.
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

	/**
	 * \}
	 */

} // namespace ccm
