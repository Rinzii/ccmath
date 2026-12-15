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

#include "../config/type_support.hpp"
#include "../types/float128.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::traits
{

	// clang-format off

	template<class T>
	struct type_identity { using type = T; };

	/// is_integral with additional specializations - for internal use only. Prefer std::is_integral.

	template <typename T> struct internal_is_integral_helper : std::is_integral<T> {};
	#ifdef CCM_TYPES_HAS_INT128
	template<> struct internal_is_integral_helper<__uint128_t> : std::true_type {};
	template<> struct internal_is_integral_helper<__int128_t> : std::true_type {};
	#endif

	template <typename T>
	inline constexpr bool ccm_is_integral_v = internal_is_integral_helper<std::remove_cv_t<T>>::value;

	/// is_floating_point

	template <typename T>
	struct internal_is_floating_point_helper : std::bool_constant<
		std::is_floating_point_v<T>
#ifdef __STDCPP_FLOAT16_T__
		|| std::is_same_v<T, _Float16>
#endif
#ifdef __STDCPP_FLOAT32_T__
		|| std::is_same_v<T, _Float32>
#endif
#ifdef __STDCPP_FLOAT64_T__
		|| std::is_same_v<T, _Float64>
#endif
#ifdef __STDCPP_FLOAT128_T__
		|| std::is_same_v<T, _Float128>
#endif
#ifdef __STDCPP_BFLOAT16_T__
		|| std::is_same_v<T, __gnu_cxx::__bfloat16_t>
#endif
#ifdef CCM_TYPES_HAS_FLOAT128
		|| std::is_same_v<T, types::float128>
#endif
	> {};

	template <typename T>
	inline constexpr bool ccm_is_floating_point_v = internal_is_floating_point_helper<std::remove_cv_t<T>>::value;

	/// is_signed

	template <typename T>
	inline constexpr bool ccm_is_signed_v =
#ifdef CCM_TYPES_HAS_INT128
		std::is_same_v<std::remove_cv_t<T>, __int128_t> ||
#endif
		std::is_signed_v<T> || ccm_is_floating_point_v<T>;

	/// is_unsigned

	template <typename T>
	inline constexpr bool ccm_is_unsigned_v = ccm_is_integral_v<T> && !ccm_is_signed_v<T>;

	template <typename T> struct ccm_make_unsigned : std::make_unsigned<T> {};
#ifdef CCM_TYPES_HAS_INT128
	template <> struct ccm_make_unsigned<__int128_t> : type_identity<__uint128_t> {};
	template <> struct ccm_make_unsigned<__uint128_t> : type_identity<__uint128_t> {};
#endif
	template <typename T> using ccm_make_unsigned_t = typename ccm_make_unsigned<T>::type;

	template <typename T> struct ccm_make_signed : std::make_signed<T> {};
#ifdef CCM_TYPES_HAS_INT128
	template <> struct ccm_make_signed<__int128_t> : type_identity<__int128_t> {};
	template <> struct ccm_make_signed<__uint128_t> : type_identity<__int128_t> {};
#endif
	template <typename T> using ccm_make_signed_t = typename ccm_make_signed<T>::type;

	// clang-format on

} // namespace ccm::_internal::support::traits

/// \endcond
