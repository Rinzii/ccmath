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

#include "../../../__internal/math/extended_precision.hpp"
#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/types/normalized_float.hpp"
#include "../../basic/__fabs/kernel.hpp"
#include "../../basic/__fabs/policy.hpp"
#include "../../expo/__exp/kernel.hpp"
#include "../../expo/__log/kernel.hpp"

#include <limits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::impl
{

	template <typename T>
	constexpr T cbrt_impl(T x) noexcept
	{
		using fp_bits_t = support::fp::FPBits<T>;

		fp_bits_t const bits(x);

		if (CCM_UNLIKELY(bits.is_nan()))
		{
			return x;
		}

		if (CCM_UNLIKELY(bits.is_inf()))
		{
			return x;
		}

		if (CCM_UNLIKELY(bits.is_zero()))
		{
			return x;
		}

		const bool negative = bits.is_neg();
		if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<double>::digits)
		{
			types::NormalizedFloat<long double> normalized{bits.abs()};
			const int exponent	= normalized.exponent;
			normalized.exponent = (exponent % 3 + 3) % 3;
			const int scale		= (exponent - normalized.exponent) / 3;
			const auto mantissa = static_cast<long double>(normalized);
			const auto seed		= static_cast<double>(mantissa);
			long double root	= gen::exp_gen(gen::log_gen(seed) / 3.0);
			for (int i = 0; i < 2; ++i)
			{
				const auto square = extended::product(root, root);
				const auto cube	  = extended::multiply(square, {-root, 0.0L});
				const auto error  = extended::add({mantissa, 0.0L}, cube);
				root += error.hi / (3.0L * square.hi);
			}

			return ldexp_impl(negative ? -root : root, scale);
		}
		else
		{
			const T ax	 = support::is_constant_evaluated() ? gen::abs(x) : rt::fabs_rt(x);
			T y			 = gen::exp_gen(gen::log_gen(ax) / static_cast<T>(3));
			const T y_sq = y * y;
			y			 = ((static_cast<T>(2) * y) + (ax / y_sq)) / static_cast<T>(3);

			return negative ? -y : y;
		}
	}

} // namespace ccm::_internal::impl

/// \endcond
