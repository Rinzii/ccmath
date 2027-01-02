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
 * \file ccmath/math/numbers.hpp
 * \ingroup numbers
 * \brief Floating-point mathematical constants.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/support/floating_parameter.hpp"

/**
 * \defgroup numbers Mathematical constants
 * \brief Mathematical constants for C++17 and later.
 */

CCM_BEGIN_NAMESPACE

	namespace numbers
	{
		/**
		 * \addtogroup numbers
		 * \{
		 */

		// Values taken from llvm-project
		// https://github.com/llvm/llvm-project/blob/main/libcxx/include/numbers

		// These are added here to still offer support for c++17.

		/**
		 * \brief The base of the natural logarithm.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real e_v = static_cast<Real>(2.71828182845904523536028747135266249775724709L);

		/**
		 * \brief The base-two logarithm of e.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real log2e_v = static_cast<Real>(1.44269504088896340735992468100189213742664595L);

		/**
		 * \brief The base-ten logarithm of e.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real log10e_v = static_cast<Real>(0.43429448190325182765112891891660508229439701L);

		/**
		 * \brief The ratio of a circle's circumference to its diameter.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real pi_v = static_cast<Real>(3.14159265358979323846264338327950288419716940L);

		/**
		 * \brief The reciprocal of pi.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real inv_pi_v = static_cast<Real>(0.31830988618379067153776752674502872406891929L);

		/**
		 * \brief The reciprocal of the square root of pi.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real inv_sqrtpi_v = static_cast<Real>(0.56418958354775628694807945156077258584405063L);

		/**
		 * \brief The natural logarithm of 2.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real ln2_v = static_cast<Real>(0.69314718055994530941723212145817656807550013L);

		/**
		 * \brief The natural logarithm of 10.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real ln10_v = static_cast<Real>(2.30258509299404568401799145468436420760110149L);

		/**
		 * \brief The positive square root of 2.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real sqrt2_v = static_cast<Real>(1.41421356237309504880168872420969807856967188L);

		/**
		 * \brief The positive square root of 3.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real sqrt3_v = static_cast<Real>(1.73205080756887729352744634150587236694280525L);

		/**
		 * \brief The reciprocal of the square root of 3.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real inv_sqrt3_v = static_cast<Real>(0.57735026918962576450914878050195745564760175L);

		/**
		 * \brief The Euler-Mascheroni constant.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real egamma_v = static_cast<Real>(0.57721566490153286060651209008240243104215934L);

		/**
		 * \brief The golden ratio.
		 * \tparam Real Floating-point type of the constant.
		 */
		template <typename Real, _internal::support::traits::enable_if_floating_t<Real> = true>
		inline constexpr Real phi_v = static_cast<Real>(1.61803398874989484820458683436563811772030918L);

		inline constexpr double e		   = e_v<double>;		   ///< The base of the natural logarithm as a double.
		inline constexpr double log2e	   = log2e_v<double>;	   ///< The base-two logarithm of e as a double.
		inline constexpr double log10e	   = log10e_v<double>;	   ///< The base-ten logarithm of e as a double.
		inline constexpr double pi		   = pi_v<double>;		   ///< The ratio of a circle's circumference to its diameter as a double.
		inline constexpr double inv_pi	   = inv_pi_v<double>;	   ///< The reciprocal of pi as a double.
		inline constexpr double inv_sqrtpi = inv_sqrtpi_v<double>; ///< The reciprocal of the square root of pi as a double.
		inline constexpr double ln2		   = ln2_v<double>;		   ///< The natural logarithm of 2 as a double.
		inline constexpr double ln10	   = ln10_v<double>;	   ///< The natural logarithm of 10 as a double.
		inline constexpr double sqrt2	   = sqrt2_v<double>;	   ///< The positive square root of 2 as a double.
		inline constexpr double sqrt3	   = sqrt3_v<double>;	   ///< The positive square root of 3 as a double.
		inline constexpr double inv_sqrt3  = inv_sqrt3_v<double>;  ///< The reciprocal of the square root of 3 as a double.
		inline constexpr double egamma	   = egamma_v<double>;	   ///< The Euler-Mascheroni constant as a double.
		inline constexpr double phi		   = phi_v<double>;		   ///< The golden ratio as a double.

		/**
		 * \}
		 */
	} // namespace numbers

CCM_END_NAMESPACE
