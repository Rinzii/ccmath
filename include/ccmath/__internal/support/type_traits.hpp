/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Wrapper for type_traits with additional specializations

#pragma once

#include "../config/abi.hpp"
#include "../config/type_support.hpp"
#include "../cpp/type_traits.hpp"
#include "floating_parameter.hpp"
#include "integral_constant.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::traits
	{
		// clang-format off

		using cpp::type_identity;

		/// is_integral with additional specializations - for internal use only. Prefer std::is_integral.

		template <typename T> struct internal_is_integral_helper : bool_constant<cpp::is_integral_v<T>> {};
	#ifdef CCM_TYPES_HAS_INT128
		template<> struct internal_is_integral_helper<__uint128_t> : true_type {};
		template<> struct internal_is_integral_helper<__int128_t> : true_type {};
	#endif

		template <typename T>
		inline constexpr bool ccm_is_integral_v = internal_is_integral_helper<cpp::remove_cv_t<T>>::value;

		/// is_floating_point

		template <typename T, typename = void>
		struct internal_is_floating_point_helper : false_type {};

		template <typename T>
		struct internal_is_floating_point_helper<T, cpp::void_t<enable_if_floating_t<T>>> : true_type {};

		template <typename T>
		inline constexpr bool ccm_is_floating_point_v = internal_is_floating_point_helper<T>::value;

		/// is_signed

		template <typename T>
		inline constexpr bool ccm_is_signed_v =
#ifdef CCM_TYPES_HAS_INT128
			cpp::is_same_v<cpp::remove_cv_t<T>, __int128_t> ||
#endif
			cpp::is_signed_v<T> || ccm_is_floating_point_v<T>;

		/// is_unsigned

		template <typename T>
		inline constexpr bool ccm_is_unsigned_v = ccm_is_integral_v<T> && !ccm_is_signed_v<T>;

		template <typename T> struct ccm_make_unsigned : cpp::make_unsigned<T> {};
#ifdef CCM_TYPES_HAS_INT128
		template <> struct ccm_make_unsigned<__int128_t> : type_identity<__uint128_t> {};
		template <> struct ccm_make_unsigned<__uint128_t> : type_identity<__uint128_t> {};
#endif
		template <typename T> using ccm_make_unsigned_t = typename ccm_make_unsigned<T>::type;

		template <typename T> struct ccm_make_signed : cpp::make_signed<T> {};
#ifdef CCM_TYPES_HAS_INT128
		template <> struct ccm_make_signed<__int128_t> : type_identity<__int128_t> {};
		template <> struct ccm_make_signed<__uint128_t> : type_identity<__int128_t> {};
#endif
		template <typename T> using ccm_make_signed_t = typename ccm_make_signed<T>::type;

		// clang-format on

		template <typename T, typename U>
		inline constexpr bool is_fp_no_wider_v = cpp::is_floating_point_v<T> && cpp::is_floating_point_v<U> && sizeof(T) <= sizeof(U);
	} // namespace support::traits

CCM_END_INTERNAL_NAMESPACE

/// \endcond
