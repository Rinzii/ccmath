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
 * \file ccmath/ext/step.hpp
 * \ingroup ext
 * \brief Threshold comparisons with a numeric result.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/type_traits.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		/**
		 * \brief Evaluates a step at a threshold.
		 * \tparam T Arithmetic type other than bool.
		 * \param edge Threshold.
		 * \param value Value to compare with the threshold.
		 * \return Zero if value is less than edge or one otherwise.
		 */
		template <typename T, _internal::cpp::enable_if_arithmetic_except_bool_t<T> = true>
		constexpr T step(T edge, T value) noexcept
		{
			return value < edge ? T(0) : T(1);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
