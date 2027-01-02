/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Portions of this code was borrowed from the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#pragma once

#include "../../config/abi.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../predef/unlikely.hpp" // IWYU pragma: keep
#include "../../types/optional.hpp"
#include "../fenv/host_fenv.hpp"
#include "../fenv/rounding_mode.hpp"
#include "../type_traits.hpp"
#include "directional_rounding_utils.hpp" // IWYU pragma: keep
#include "fp_bits.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp
	{
		template <typename T, cpp::size_t N>
		struct ExceptValues
		{
			static_assert(traits::ccm_is_floating_point_v<T>, "ExceptValues requires a floating-point type.");

			using StorageType = typename FPBits<T>::storage_type;

			struct Mapping
			{
				StorageType input;
				StorageType rnd_towardzero_result;
				StorageType rnd_upward_offset;
				StorageType rnd_downward_offset;
				StorageType rnd_tonearest_offset;
			};

			Mapping values[N];

			[[nodiscard]] constexpr types::Optional<T> lookup(StorageType x_bits) const
			{
				for (cpp::size_t i = 0; i < N; ++i)
				{
					if (CCM_UNLIKELY(x_bits == values[i].input))
					{
						StorageType out_bits = values[i].rnd_towardzero_result;
						switch (fenv::get_rounding_mode())
						{
						case CCM_FE_UPWARD	 : out_bits += values[i].rnd_upward_offset; break;
						case CCM_FE_DOWNWARD : out_bits += values[i].rnd_downward_offset; break;
						case CCM_FE_TONEAREST: out_bits += values[i].rnd_tonearest_offset; break;
						default				 : break;
						}

						return FPBits<T>(out_bits).get_val();
					}
				}

				return {};
			}

			[[nodiscard]] constexpr types::Optional<T> lookup_odd(StorageType x_abs, bool sign) const
			{
				for (cpp::size_t i = 0; i < N; ++i)
				{
					if (CCM_UNLIKELY(x_abs == values[i].input))
					{
						StorageType out_bits = values[i].rnd_towardzero_result;
						switch (fenv::get_rounding_mode())
						{
						case CCM_FE_UPWARD:
							if (sign)
							{
								out_bits += values[i].rnd_downward_offset;
							}
							else
							{
								out_bits += values[i].rnd_upward_offset;
							}

							break;
						case CCM_FE_DOWNWARD:
							if (sign)
							{
								out_bits += values[i].rnd_upward_offset;
							}
							else
							{
								out_bits += values[i].rnd_downward_offset;
							}

							break;
						case CCM_FE_TONEAREST: out_bits += values[i].rnd_tonearest_offset; break;
						default				 : break;
						}

						T result = FPBits<T>(out_bits).get_val();
						if (sign)
						{
							result = -result;
						}

						return result;
					}
				}

				return {};
			}
		};
	} // namespace support::fp

CCM_END_INTERNAL_NAMESPACE

/// \endcond
