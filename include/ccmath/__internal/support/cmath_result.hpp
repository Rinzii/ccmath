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

#include "../config/abi.hpp"
#include "../cpp/type_traits.hpp"
#include "../predef/unlikely.hpp"
#include "bits.hpp"
#include "fp/range_result.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		template <typename T>
		using cmath_promote_t = cpp::conditional_t<cpp::is_integral_v<T>, double, cpp::remove_cv_t<T>>;

		template <typename... Args>
		using cmath_result_t = cpp::common_type_t<cmath_promote_t<Args>...>;

		template <typename... Args>
		using enable_if_arithmetic_t = cpp::enable_if_t<(cpp::is_arithmetic_v<Args> && ...) && cpp::is_floating_point_v<cmath_result_t<Args...>>>;

		template <typename T, typename... Rest>
		inline constexpr bool same_arguments_v = (cpp::is_same_v<T, Rest> && ...);

		template <typename T, typename... Rest>
		inline constexpr bool same_floating_v = cpp::is_floating_point_v<T> && same_arguments_v<T, Rest...>;

		template <typename... Args>
		using enable_if_mixed_arithmetic_t = cpp::enable_if_t<!same_floating_v<Args...>, enable_if_arithmetic_t<Args...>>;

		template <typename Common, typename... Args>
		using enable_if_mixed_t = cpp::enable_if_t<!same_arguments_v<Common, Args...>>;

		template <typename To, typename From>
		[[nodiscard]] constexpr To cmath_promote(From & value) noexcept(noexcept(static_cast<To>(value)))
		{
			using Source = cpp::remove_cv_t<From>;
			if constexpr (cpp::is_floating_point_v<Source> && cpp::is_floating_point_v<To> && !cpp::is_same_v<Source, To>)
			{
				using In  = fp::FPBits<Source>;
				using Out = fp::FPBits<To>;
				static_assert(Out::fraction_length >= In::fraction_length);
				const In bits(value);

				// Widen subnormals using their bits as DAZ can turn them into zero during conversion.
				if constexpr (Out::exponent_bias - In::exponent_bias >= In::fraction_length)
				{
					if (CCM_UNLIKELY(bits.is_subnormal() && !bits.is_zero()))
					{
						using U				= typename Out::storage_type;
						const int shift		= static_cast<int>(In::fraction_length) + 1 - bit_width(bits.get_mantissa());
						const U significand = static_cast<U>(bits.get_mantissa()) << (Out::fraction_length - In::fraction_length + shift);
						return Out::create_value(bits.sign(), static_cast<U>(Out::exponent_bias + 1 - In::exponent_bias - shift), significand).get_val();
					}
				}

				if (bits.is_nan())
				{
					if (bits.is_signaling_nan())
					{
						fenv::raise_except_if_required(CCM_FE_INVALID);
					}

					const auto fraction = static_cast<typename Out::storage_type>(bits.get_mantissa()) << (Out::fraction_length - In::fraction_length);
					return Out::quiet_nan(bits.sign(), fraction).get_val();
				}
			}

			return static_cast<To>(value);
		}
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

CCM_BEGIN_NAMESPACE

	namespace detail
	{
		template <typename... Args>
		struct CCM_DETAIL_HIDDEN same_floating : _internal::cpp::enable_if<_internal::support::same_floating_v<Args...>, bool>
		{};

		template <typename, typename... Args>
		struct CCM_DETAIL_HIDDEN same_arguments
		{};

		template <typename... Args>
		struct same_arguments<_internal::cpp::void_t<_internal::cpp::common_type_t<Args...>>, Args...>
			: _internal::cpp::enable_if<_internal::support::same_arguments_v<_internal::cpp::common_type_t<Args...>, Args...>, bool>
		{};
	} // namespace detail

CCM_END_NAMESPACE

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		template <typename... Args>
		using enable_if_same_floating_t = typename ccm::detail::same_floating<Args...>::type;

		template <typename... Args>
		using enable_if_same_t = typename ccm::detail::same_arguments<void, Args...>::type;
	} // namespace support

CCM_END_INTERNAL_NAMESPACE
