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

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/math/extended_precision.hpp"
#include "../../../__internal/math/fmanip/ldexp_impl.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fp/fp_bits.hpp"
#include "../../../__internal/types/normalized_float.hpp"
#include "../../expo/__exp/kernel.hpp"
#include "../../expo/__log/kernel.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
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
			if constexpr (cpp::numeric_limits<T>::digits > 53)
			{
				// After scaling into [1, 8), a binary64 seed needs one Newton correction for binary80 and two for binary128.
				types::NormalizedFloat<T> norm(bits.abs());
				const int rem = (norm.exponent % 3 + 3) % 3;
				const int k	  = (norm.exponent - rem) / 3;
				norm.exponent = rem;
				const T a	  = static_cast<T>(norm);
				auto root	  = static_cast<T>(cbrt_gen(static_cast<double>(a)));
				for (int i = 0; i < (cpp::numeric_limits<T>::digits > 64 ? 2 : 1); ++i)
				{
					const auto square		 = _internal::impl::extended::product(root, root);
					const auto negative_cube = _internal::impl::extended::multiply(square, {-root, 0.0L});
					const auto residual		 = _internal::impl::extended::add({a, 0.0L}, negative_cube);
					root += residual.hi / (3.0L * square.hi);
				}

				return _internal::impl::ldexp_impl(negative ? -root : root, k);
			}

			const T ax = bits.abs().get_val();

			T y			 = exp_gen(log_gen(ax) / static_cast<T>(3));
			const T y_sq = y * y;
			y			 = ((static_cast<T>(2) * y) + (ax / y_sq)) / static_cast<T>(3);

			return negative ? -y : y;
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
