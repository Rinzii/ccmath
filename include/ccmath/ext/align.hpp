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
 * \file ccmath/ext/align.hpp
 * \ingroup ext
 * \brief Integer alignment to a power of two.
 */

#pragma once

#include "../__internal/config/abi.hpp"
#include "../__internal/cpp/cstdint.hpp"
#include "../__internal/cpp/limits.hpp"
#include "../__internal/cpp/type_traits.hpp"
#include "../__internal/support/bits.hpp"

CCM_BEGIN_NAMESPACE

	namespace ext
	{
		/**
		 * \addtogroup ext
		 * \{
		 */

		namespace AlignmentRounding
		{
			/**
			 * \ingroup ext_alignment
			 * \brief Selects the alignment boundary above or below a value.
			 */
			enum class Direction : char
			{
				eUp,   ///< Round toward positive infinity.
				eDown, ///< Round toward negative infinity.
			};
		} // namespace AlignmentRounding

		namespace AR = AlignmentRounding;

		/**
		 * \brief Rounds an integer to a multiple of the alignment.
		 * \tparam T Integer type of the value and result.
		 * \tparam alignment Nonzero power of two.
		 * \tparam mode Rounding direction, either eUp or eDown.
		 * \param value Integer to align.
		 * \return The first aligned value at or beyond value in the requested direction.
		 */
		template <typename T, _internal::cpp::size_t alignment, AR::Direction mode, _internal::cpp::enable_if_integral_t<T> = true>
		constexpr T align(T value) noexcept
		{
			static_assert(alignment != 0, "Alignment must be non-zero");
			static_assert(_internal::support::has_single_bit(alignment), "Alignment must be a power of two");
			static_assert(alignment - 1 <= static_cast<_internal::cpp::uintmax_t>(_internal::cpp::numeric_limits<T>::max()), "Alignment is too large for T");

			if constexpr (mode == AR::Direction::eUp)
			{
				/*
				 * What is happening here:
				 * 1. (alignment - 1)
				 *   - First, we subtract 1 from the alignment value. This is done to prepare for rounding up.
				 *   - For example, if alignment is 8, then (alignment - 1) is 7.
				 * 2. (value + (alignment - 1))
				 * 	 - Next, we add (alignment - 1) to value. This ensures that any remainder when value is divided by
				 * 	 	alignment is accounted for, effectively pushing value to the next alignment boundary. This step handles the rounding up.
				 * 3. ~(alignment - 1)
				 *   - The bitwise NOT operator ~ is then applied to (alignment - 1). This flips all the bits.
				 *   	If (alignment - 1) is 7 (0000 0111 in binary), then ~(alignment - 1) becomes 1111 1000 in binary.
				 *   	This creates a mask that clears the lower bits up to the alignment boundary.
				 * 4. (value + (alignment - 1)) & ~(alignment - 1)
				 *   - Finally, we perform a bitwise AND between the adjusted value and the mask created by ~(alignment - 1).
				 *   	This operation zeroes out the lower bits that fall within the alignment range, effectively rounding
				 *   	value up to the nearest multiple of alignment.
				 */
				const T align_mask = static_cast<T>(alignment - 1);
				if (value > static_cast<T>(_internal::cpp::numeric_limits<T>::max() - align_mask))
				{
					return T{};
				}

				return static_cast<T>((value + align_mask) & ~align_mask);
			}
			else
			{
				/*
				 * What is happening here:
				 * 1. (alignment - 1)
				 *   - First, we subtract 1 from the alignment value. This is done to prepare for rounding down.
				 *   - For example, if alignment is 8, then (alignment - 1) is 7 (0000 0111 in binary).
				 * 2. ~(alignment - 1)
				 *   - The bitwise NOT operator ~ is then applied to (alignment - 1). This flips all the bits.
				 *   - If (alignment - 1) is 7 (0000 0111 in binary), then ~(alignment - 1) becomes 248 (1111 1000 in binary).
				 *   - This creates a mask that clears the lower bits up to the alignment boundary.
				 * 3. value & ~(alignment - 1)
				 *   - Finally, we perform a bitwise AND between the value and the mask created by ~(alignment - 1).
				 *   - This operation zeroes out the lower bits that fall within the alignment range, effectively rounding
				 *     value down to the nearest multiple of alignment.
				 */
				const T align_mask = static_cast<T>(alignment - 1);
				return static_cast<T>(value & ~align_mask);
			}
		}

		/**
		 * \brief Rounds an integer up to an alignment boundary.
		 * \tparam T Integer type of the value and result.
		 * \tparam alignment Nonzero power of two.
		 * \param value Integer to align.
		 * \return The smallest multiple of alignment greater than or equal to value.
		 */
		template <typename T, _internal::cpp::size_t alignment, _internal::cpp::enable_if_integral_t<T> = true>
		constexpr T align_up(T value) noexcept
		{
			return align<T, alignment, AR::Direction::eUp>(value);
		}

		/**
		 * \brief Rounds an integer down to an alignment boundary.
		 * \tparam T Integer type of the value and result.
		 * \tparam alignment Nonzero power of two.
		 * \param value Integer to align.
		 * \return The largest multiple of alignment less than or equal to value.
		 */
		template <typename T, _internal::cpp::size_t alignment, _internal::cpp::enable_if_integral_t<T> = true>
		constexpr T align_down(T value) noexcept
		{
			return align<T, alignment, AR::Direction::eDown>(value);
		}

		/**
		 * \}
		 */
	} // namespace ext

CCM_END_NAMESPACE
