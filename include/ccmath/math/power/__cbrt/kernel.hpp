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

#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/types/normalized_float.hpp"
#include "../../expo/__exp/kernel.hpp"
#include "../../expo/__log/kernel.hpp"

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::gen
{

	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T cbrt_gen(T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		fp_bits_t const bits(x);

		if (CCM_UNLIKELY(bits.is_nan()))
		{
			return support::fp::nan_from_inputs(x);
		}

		if (CCM_UNLIKELY(bits.is_inf() || bits.is_zero()))
		{
			return x;
		}

		const bool negative = bits.is_neg();
		if constexpr (std::numeric_limits<T>::digits > 53)
		{
			// After scaling into [1, 8), a binary64 seed needs one Newton correction for binary80 and two for binary128.
			types::NormalizedFloat<T> norm(bits.abs());
			const int rem = (norm.exponent % 3 + 3) % 3;
			const int k	  = (norm.exponent - rem) / 3;
			norm.exponent = rem;
			const T a	  = static_cast<T>(norm);
			T root		  = T(cbrt_gen(static_cast<double>(a)));
			if constexpr (std::numeric_limits<T>::digits > 64)
			{
				root += (a / (root * root) - root) / T{3};
			}
			const T correction = (a / (root * root) - root) / T{3};
			return _internal::impl::ldexp_impl(negative ? -root - correction : root + correction, k);
		}

		const T ax = bits.abs().get_val();

		T y			 = exp_gen(log_gen(ax) / static_cast<T>(3));
		const T y_sq = y * y;
		y			 = ((static_cast<T>(2) * y) + (ax / y_sq)) / static_cast<T>(3);

		return negative ? -y : y;
	}

} // namespace ccm::_internal::gen

/// \endcond
