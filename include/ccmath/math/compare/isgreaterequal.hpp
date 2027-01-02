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
 * \file ccmath/math/compare/isgreaterequal.hpp
 * \ingroup compare
 * \brief Greater-than-or-equal comparison for arithmetic arguments.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__isunordered/kernel.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup compare
	 * \{
	 */

	/**
	 * \brief Tests whether x is greater than or equal to y.
	 * \tparam T Floating-point type of both operands.
	 * \param x Left operand.
	 * \param y Right operand.
	 * \return true if x is greater than or equal to y, false otherwise.
	 */
	template <typename T, _internal::cpp::enable_if_floating_point_t<T> = true>
	CCM_ALWAYS_INLINE constexpr bool isgreaterequal(T x, T y) noexcept
	{
		using Bits = _internal::support::fp::FPBits<T>;
		const Bits a(x), b(y);
		if (_internal::gen::isunordered_gen(x, y))
		{
			return false;
		}

		return _internal::gen::order_key<false>(a) >= _internal::gen::order_key<false>(b);
	}

	/**
	 * \brief Compares the operands after conversion to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of x.
	 * \tparam Arithmetic2 Arithmetic type of y.
	 * \param x Left operand.
	 * \param y Right operand.
	 * \return true if x is greater than or equal to y after conversion, false otherwise.
	 */
	template <typename Arithmetic1, typename Arithmetic2, typename = _internal::support::enable_if_arithmetic_t<Arithmetic1, Arithmetic2>>
	constexpr bool isgreaterequal(Arithmetic1 x, Arithmetic2 y) noexcept
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::isgreaterequal(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \}
	 */

CCM_END_NAMESPACE
