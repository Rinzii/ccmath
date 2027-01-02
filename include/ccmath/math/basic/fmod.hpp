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
 * \file ccmath/math/basic/fmod.hpp
 * \ingroup basic
 * \brief Floating-point remainders with the quotient truncated toward zero.
 */

#pragma once

#include "../../__internal/config/abi.hpp"
#include "../../__internal/cpp/type_traits.hpp"
#include "../../__internal/support/cmath_result.hpp"
#include "__fmod/fmod_impl.hpp"

CCM_BEGIN_NAMESPACE
	/**
	 * \addtogroup basic
	 * \{
	 */

	/**
	 * \brief Computes the remainder after truncating the quotient toward zero.
	 */
	template <typename Real, _internal::cpp::enable_if_floating_point_t<Real> = true>
	constexpr Real fmod(Real x, Real y)
	{
		return _internal::impl::remainder_kernel<false>(x, y);
	}

	/**
	 * \brief Computes the truncating remainder after conversion to a common floating-point type.
	 */
	template <typename T, typename U = T, typename = _internal::support::enable_if_mixed_arithmetic_t<T, U>>
	constexpr auto fmod(T x, U y)
	{
		using shared_type = _internal::support::cmath_result_t<T, U>;
		return ccm::fmod<shared_type>(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}

	/**
	 * \brief Single-precision form of ccm::fmod.
	 */
	constexpr float fmodf(float x, float y)
	{
		return fmod<float>(x, y);
	}

	/**
	 * \brief Long double form of ccm::fmod.
	 */
	constexpr long double fmodl(long double x, long double y)
	{
		return fmod<long double>(x, y);
	}

	/**
	 * \}
	 */

#ifndef CCM_DOXYGEN
	template <typename T, typename U, _internal::support::enable_if_same_floating_t<T, U> = true>
	constexpr T fmod(T x, T y)
	{
		return ccm::fmod<T>(x, y);
	}
#endif

CCM_END_NAMESPACE
