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

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace types
	{
		template <typename T>
		class Optional
		{
			static_assert(cpp::is_trivially_copyable_v<T>, "Optional requires a trivially copyable value type");

		public:
			constexpr Optional() noexcept : m_empty{}, m_has_value(false) {}

			constexpr Optional(const T & value) noexcept : m_value(value), m_has_value(true) {}

			[[nodiscard]] constexpr bool has_value() const noexcept
			{
				return m_has_value;
			}

			[[nodiscard]] constexpr explicit operator bool() const noexcept
			{
				return has_value();
			}

			[[nodiscard]] constexpr T & operator*() noexcept
			{
				return m_value;
			}

			[[nodiscard]] constexpr const T & operator*() const noexcept
			{
				return m_value;
			}

			[[nodiscard]] constexpr T value_or(const T & fallback) const noexcept
			{
				return m_has_value ? m_value : fallback;
			}

		private:
			union
			{
				unsigned char m_empty;
				T m_value;
			};

			bool m_has_value;
		};
	} // namespace types

CCM_END_INTERNAL_NAMESPACE

/// \endcond
