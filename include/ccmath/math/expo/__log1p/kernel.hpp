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
#include "../../../__internal/math/expo/extended.hpp"
#include "../../../__internal/predef/unlikely.hpp"
#include "../../../__internal/support/fenv/fenv_support.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "log1p_impl.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T, cpp::enable_if_floating_point_t<T> = true>
		constexpr T log1p_gen(T num) noexcept
		{
			const support::fp::FPBits<T> bits(num);
			if (CCM_UNLIKELY(!bits.is_finite()))
			{
				if (bits.is_nan())
				{
					return support::fp::nan_from_inputs(num);
				}

				if (bits.is_pos())
				{
					return num;
				}
			}

			if (bits.is_zero())
			{
				return num;
			}

			if (CCM_UNLIKELY(num <= T(-1)))
			{
				if (num == T(-1))
				{
					support::fenv::report_error(ERANGE, CCM_FE_DIVBYZERO);
					return -cpp::numeric_limits<T>::infinity();
				}

				return support::fp::domain_error(-cpp::numeric_limits<T>::quiet_NaN());
			}

			if (support::is_constant_evaluated() && support::fp::constant_inexact_subnormal(num))
			{
				return num;
			}

			if constexpr (cpp::is_same_v<T, float>)
			{
				return _internal::impl::log1p_float_impl(num);
			}
			else if constexpr (cpp::numeric_limits<T>::digits > 53)
			{
				return _internal::impl::extended::logarithm<_internal::impl::extended::Logarithm::one_plus>(num);
			}
			else
			{
				return static_cast<T>(_internal::impl::log1p_double_impl(static_cast<double>(num)));
			}
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE

/// \endcond
