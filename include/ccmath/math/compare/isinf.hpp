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
 * \file ccmath/math/compare/isinf.hpp
 * \ingroup compare
 * \brief Detection of positive and negative infinity.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "__isinf/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether a value is infinite.
	 */
	template <typename T, _internal::cpp::enable_if_non_integral_t<T> = true>
	constexpr bool isinf(T num) noexcept
	{
		return _internal::gen::isinf_gen(num);
	}

	/**
	 * \brief Tests an integer for infinity.
	 */
	template <typename Integer, _internal::cpp::enable_if_integral_t<Integer> = true>
	constexpr bool isinf([[maybe_unused]] Integer num) noexcept
	{
		return false; // Integers cannot be infinite
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
