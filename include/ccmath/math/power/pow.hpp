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
 * \file ccmath/math/power/pow.hpp
 * \ingroup power
 * \brief Real powers for floating-point and integer arguments.
 */

#pragma once

#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/power/__pow/builtin.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "ccmath/math/power/__pow/policy.hpp"

#include <type_traits>

/**
 * \cond CCMATH_INTERNAL
 */
namespace ccm::_internal::detail
{

	template <typename T>
	using cmath_pow_argument_t = std::conditional_t<std::is_integral_v<std::remove_cv_t<T>>, double, std::remove_cv_t<T>>;

	template <typename T, typename U>
	struct cmath_pow_result
	{
		using left_type	 = cmath_pow_argument_t<T>;
		using right_type = cmath_pow_argument_t<U>;

		using type = std::conditional_t<std::is_same_v<left_type, long double> || std::is_same_v<right_type, long double>, long double,
										std::conditional_t<std::is_same_v<left_type, double> || std::is_same_v<right_type, double>, double, float>>;
	};

	template <typename T, typename U>
	using cmath_pow_result_t = typename cmath_pow_result<T, U>::type;

} // namespace ccm::_internal::detail

/**
 * \endcond
 */

namespace ccm
{
	/**
	 * \addtogroup power
	 * \{
	 */

	/**
	 * \brief Raises a floating-point base to a real exponent.
	 * \tparam T Floating-point type of the arguments and result.
	 * \param base Base of the power.
	 * \param exp Exponent of the power.
	 * \return The value of base raised to exp, or NaN if base is finite and negative and exp is finite and nonintegral.
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T pow(T base, T exp)
	{
#ifdef CCM_CONFIG_DETERMINISTIC
		// long double has no cross-hardware-portable format, so deterministic mode evaluates it in
		// double precision (overriding native powl and any reduced-precision-powl setting) to keep
		// the public result bit-identical everywhere. The native long double kernel stays reachable
		// through ccm::_internal::gen::pow_gen for internal use.
		if constexpr (std::is_same_v<T, long double>)
		{
			return static_cast<long double>(ccm::pow<double>(static_cast<double>(base), static_cast<double>(exp)));
		}
		else
#endif
		{
			if (!_internal::support::is_constant_evaluated())
			{
				return _internal::rt::pow_rt(base, exp);
			}

			const T reference = _internal::gen::pow_gen(base, exp);
			if constexpr (!std::is_same_v<T, double> && _internal::builtin::has_constexpr_pow<T> &&
						  _internal::support::fenv::constant_eval_rounding_mode() == CCM_FE_TONEAREST)
			{
				if (_internal::builtin::can_fold(reference, base, exp))
				{
					return _internal::builtin::pow_ct(base, exp);
				}
			}

			return reference;
		}
	}

	/**
	 * \brief Computes a power after converting both arguments to a common floating-point type.
	 * \tparam Arithmetic1 Arithmetic type of the base.
	 * \tparam Arithmetic2 Arithmetic type of the exponent.
	 * \param base Integer or floating-point base.
	 * \param exp Integer or floating-point exponent.
	 * \return The power as long double if either argument is long double, or as double otherwise.
	 */
	template <typename Arithmetic1, typename Arithmetic2,
			  std::enable_if_t<std::is_arithmetic_v<Arithmetic1> && std::is_arithmetic_v<Arithmetic2> &&
								   !(std::is_floating_point_v<Arithmetic1> && std::is_same_v<std::remove_cv_t<Arithmetic1>, std::remove_cv_t<Arithmetic2>>),
							   bool> = true>
	constexpr auto pow(Arithmetic1 base, Arithmetic2 exp)
	{
		using result_type = _internal::detail::cmath_pow_result_t<Arithmetic1, Arithmetic2>;
		return ccm::pow<result_type>(static_cast<result_type>(base), static_cast<result_type>(exp));
	}

	/**
	 * \brief Single-precision form of ccm::pow.
	 * \param base Base of the power.
	 * \param exp Exponent of the power.
	 * \return The value of base raised to exp as a float.
	 */
	constexpr float powf(float base, float exp)
	{
		return ccm::pow<float>(base, exp);
	}

	/**
	 * \brief Long double form of ccm::pow.
	 * \param base Base of the power.
	 * \param exp Exponent of the power.
	 * \return The value of base raised to exp as a long double.
	 *
	 * \note When \c CCM_CONFIG_DETERMINISTIC is defined, both arguments are converted to double before evaluation.
	 */
	constexpr long double powl(long double base, long double exp)
	{
		return ccm::pow<long double>(base, exp);
	}

	/**
	 * \}
	 */

} // namespace ccm
