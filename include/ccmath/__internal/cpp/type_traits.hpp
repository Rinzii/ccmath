/*
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../config/abi.hpp"
#include "../predef/has_builtin.hpp"
#include "../support/integral_constant.hpp"
#include "cstdint.hpp"

#include <type_traits>

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace cpp
	{
		template <typename...>
		using void_t = void;

		template <typename T>
		struct type_identity
		{
			using type = T;
		};

		template <bool, typename T>
		struct enable_if
		{};

		template <typename T>
		struct enable_if<true, T> : type_identity<T>
		{};

		template <bool Condition, typename T = void>
		using enable_if_t = typename enable_if<Condition, T>::type;

		template <bool, typename T, typename>
		struct conditional : type_identity<T>
		{};

		template <typename T, typename U>
		struct conditional<false, T, U> : type_identity<U>
		{};

		template <bool Condition, typename T, typename U>
		using conditional_t = typename conditional<Condition, T, U>::type;

		template <typename, typename>
		inline constexpr bool is_same_v = false;

		template <typename T>
		inline constexpr bool is_same_v<T, T> = true;

		template <typename T>
		struct remove_cv : type_identity<T>
		{};

		template <typename T>
		struct remove_cv<const T> : type_identity<T>
		{};

		template <typename T>
		struct remove_cv<volatile T> : type_identity<T>
		{};

		template <typename T>
		struct remove_cv<const volatile T> : type_identity<T>
		{};

		template <typename T>
		using remove_cv_t = typename remove_cv<T>::type;

		template <typename T>
		struct remove_reference : type_identity<T>
		{};

		template <typename T>
		struct remove_reference<T &> : type_identity<T>
		{};

		template <typename T>
		struct remove_reference<T &&> : type_identity<T>
		{};

		template <typename T>
		using remove_reference_t = typename remove_reference<T>::type;

		template <typename T>
		inline constexpr bool is_volatile_v = false;

		template <typename T>
		inline constexpr bool is_volatile_v<volatile T> = true;

		template <typename T>
		struct remove_all_extents : type_identity<T>
		{};

		template <typename T>
		struct remove_all_extents<T[]> : remove_all_extents<T>
		{};

		template <typename T, size_t N>
		struct remove_all_extents<T[N]> : remove_all_extents<T>
		{};

		template <typename T>
		using remove_all_extents_t = typename remove_all_extents<T>::type;

		template <typename T>
		inline constexpr bool is_array_v = !is_same_v<T, remove_all_extents_t<T>>;

		template <typename T>
		inline constexpr size_t extent_v = 0;

		template <typename T, size_t N>
		inline constexpr size_t extent_v<T[N]> = N;

		namespace detail
		{
			template <typename T>
			inline constexpr bool pointer = false;

			template <typename T>
			inline constexpr bool pointer<T *> = true;

			template <typename T>
			inline constexpr bool member_pointer = false;

			template <typename T, typename C>
			inline constexpr bool member_pointer<T C::*> = true;
		} // namespace detail

		template <typename T>
		inline constexpr bool is_pointer_v = detail::pointer<remove_cv_t<T>>;

		template <typename T>
		inline constexpr bool is_member_pointer_v = detail::member_pointer<remove_cv_t<T>>;

#if (CCM_HAS_BUILTIN(__is_enum) && CCM_HAS_BUILTIN(__is_union) && CCM_HAS_BUILTIN(__is_trivially_copyable)) || defined(_MSC_VER)
		template <typename T>
		inline constexpr bool is_enum_v = __is_enum(T);

		template <typename T>
		inline constexpr bool is_union_v = __is_union(T);

		template <typename T>
		inline constexpr bool is_trivially_copyable_v = __is_trivially_copyable(T);
#else
		using std::is_enum_v;
		using std::is_trivially_copyable_v;
		using std::is_union_v;
#endif

		namespace detail
		{
			template <typename T, typename... Types>
			inline constexpr bool one_of = (is_same_v<T, Types> || ...);

			template <typename T>
			inline constexpr bool standard_integer = one_of<T, bool, char, signed char, unsigned char, wchar_t, char16_t, char32_t, short, unsigned short, int,
															unsigned int, long, unsigned long, long long, unsigned long long>;

#ifdef __cpp_char8_t
			template <>
			inline constexpr bool standard_integer<char8_t> = true;
#endif

			template <typename T>
			inline constexpr bool standard_float = one_of<T, float, double, long double>;

			template <typename T>
			inline constexpr bool standard_arithmetic = standard_integer<T> || standard_float<T>;

			template <typename T, bool = standard_arithmetic<T>>
			struct arithmetic : support::traits::true_type
			{
				static constexpr bool integral_type = standard_integer<T>;
				static constexpr bool floating_type = standard_float<T>;
				static constexpr bool signed_type	= static_cast<T>(-1) < static_cast<T>(0);
				static constexpr bool unsigned_type = !signed_type;
			};

			template <typename T>
			struct arithmetic<T, false> : support::traits::bool_constant<std::is_arithmetic_v<T>>
			{
				static constexpr bool integral_type = std::is_integral_v<T>;
				static constexpr bool floating_type = std::is_floating_point_v<T>;
				static constexpr bool signed_type	= std::is_signed_v<T>;
				static constexpr bool unsigned_type = std::is_unsigned_v<T>;
			};
		} // namespace detail

		template <typename T>
		inline constexpr bool is_integral_v = detail::arithmetic<remove_cv_t<T>>::integral_type;

		template <typename T>
		inline constexpr bool is_floating_point_v = detail::arithmetic<remove_cv_t<T>>::floating_type;

		template <typename T>
		inline constexpr bool is_arithmetic_v = detail::arithmetic<remove_cv_t<T>>::value;

		template <typename T>
		inline constexpr bool is_signed_v = detail::arithmetic<remove_cv_t<T>>::signed_type;

		template <typename T>
		inline constexpr bool is_unsigned_v = detail::arithmetic<remove_cv_t<T>>::unsigned_type;

		namespace detail
		{
			template <typename T, bool Signed>
			constexpr auto change_sign()
			{
				if constexpr (!is_same_v<T, remove_cv_t<T>>)
				{
					using Base		= typename decltype(change_sign<remove_cv_t<T>, Signed>())::type;
					using Qualified = conditional_t<is_volatile_v<T>, volatile Base, Base>;

					return type_identity<conditional_t<is_same_v<T, const T>, const Qualified, Qualified>>{};
				}
				else if constexpr (one_of<T, char, signed char, unsigned char>)
				{
					return type_identity<conditional_t<Signed, signed char, unsigned char>>{};
				}
				else if constexpr (one_of<T, short, unsigned short>)
				{
					return type_identity<conditional_t<Signed, short, unsigned short>>{};
				}
				else if constexpr (one_of<T, int, unsigned>)
				{
					return type_identity<conditional_t<Signed, int, unsigned>>{};
				}
				else if constexpr (one_of<T, long, unsigned long>)
				{
					return type_identity<conditional_t<Signed, long, unsigned long>>{};
				}
				else if constexpr (one_of<T, long long, unsigned long long>)
				{
					return type_identity<conditional_t<Signed, long long, unsigned long long>>{};
				}
				else if constexpr (Signed)
				{
					return std::make_signed<T>{};
				}
				else
				{
					return std::make_unsigned<T>{};
				}
			}

			template <typename... Args>
			struct common_arithmetic;

			template <typename T>
			struct common_arithmetic<T> : type_identity<T>
			{};

			template <typename T, typename U, typename... Rest>
			struct common_arithmetic<T, U, Rest...> : common_arithmetic<decltype(false ? T{} : U{}), Rest...>
			{};
		} // namespace detail

		template <typename T>
		using make_signed = decltype(detail::change_sign<T, true>());

		template <typename T>
		using make_unsigned = decltype(detail::change_sign<T, false>());

		template <typename T>
		using make_signed_t = typename make_signed<T>::type;

		template <typename T>
		using make_unsigned_t = typename make_unsigned<T>::type;

		template <typename... Args>
		using common_type_t = typename conditional_t<(detail::standard_arithmetic<remove_cv_t<Args>> && ...), detail::common_arithmetic<remove_cv_t<Args>...>,
													 std::common_type<Args...>>::type;
	} // namespace cpp

CCM_END_INTERNAL_NAMESPACE

CCM_BEGIN_NAMESPACE

	namespace detail
	{
		template <typename T>
		struct arithmetic_constraints
		{
			using floating_point	 = _internal::cpp::enable_if<_internal::cpp::is_floating_point_v<T>, bool>;
			using non_floating_point = _internal::cpp::enable_if<!_internal::cpp::is_floating_point_v<T>, bool>;
			using integral			 = _internal::cpp::enable_if<_internal::cpp::is_integral_v<T>, bool>;
			using non_integral		 = _internal::cpp::enable_if<!_internal::cpp::is_integral_v<T>, bool>;
			using signed_integer	 = _internal::cpp::enable_if<_internal::cpp::is_integral_v<T> && _internal::cpp::is_signed_v<T>, bool>;
			using unsigned_integer	 = _internal::cpp::enable_if<_internal::cpp::is_integral_v<T> && !_internal::cpp::is_signed_v<T>, bool>;
			using integer_except_bool =
				_internal::cpp::enable_if<_internal::cpp::is_integral_v<T> && !_internal::cpp::is_same_v<_internal::cpp::remove_cv_t<T>, bool>, bool>;
			using arithmetic_except_bool = _internal::cpp::enable_if<_internal::cpp::is_arithmetic_v<T> && !_internal::cpp::is_same_v<T, bool>, bool>;
		};
	} // namespace detail

CCM_END_NAMESPACE

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace cpp
	{
		template <typename T>
		using enable_if_floating_point_t = typename ccm::detail::arithmetic_constraints<T>::floating_point::type;

		template <typename T>
		using enable_if_non_floating_point_t = typename ccm::detail::arithmetic_constraints<T>::non_floating_point::type;

		template <typename T>
		using enable_if_integral_t = typename ccm::detail::arithmetic_constraints<T>::integral::type;

		template <typename T>
		using enable_if_non_integral_t = typename ccm::detail::arithmetic_constraints<T>::non_integral::type;

		template <typename T>
		using enable_if_signed_integer_t = typename ccm::detail::arithmetic_constraints<T>::signed_integer::type;

		template <typename T>
		using enable_if_unsigned_integer_t = typename ccm::detail::arithmetic_constraints<T>::unsigned_integer::type;

		template <typename T>
		using enable_if_integer_except_bool_t = typename ccm::detail::arithmetic_constraints<T>::integer_except_bool::type;

		template <typename T>
		using enable_if_arithmetic_except_bool_t = typename ccm::detail::arithmetic_constraints<T>::arithmetic_except_bool::type;
	} // namespace cpp

CCM_END_INTERNAL_NAMESPACE
