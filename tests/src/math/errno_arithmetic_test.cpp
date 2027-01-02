/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "ccmath/__internal/support/is_constant_evaluated.hpp"
#include "ccmath/math/basic.hpp"
#include "ccmath/math/compare/isnan.hpp"
#include "ccmath/math/fmanip.hpp"
#include "ccmath/math/nearest.hpp"
#include "ccmath/math/power/hypot.hpp"
#include "ccmath/math/power/sqrt.hpp"

#include <limits>

namespace
{
#if !defined(CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS) && defined(CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED)
	constexpr bool permissive = true;
#else
	constexpr bool permissive = false;
#endif

	template <auto Call, bool = ccm::isnan(Call())>
	constexpr bool can_evaluate(int)
	{
		return true;
	}

	template <auto Call>
	constexpr bool can_evaluate(...)
	{
		return false;
	}

	template <class T>
	struct Arithmetic
	{
		using Limits = std::numeric_limits<T>;

		static constexpr T sqrt_domain()
		{
			return ccm::sqrt(T(-1));
		}

		static constexpr T fmod_domain()
		{
			return ccm::fmod(T(1), T(0));
		}

		static constexpr T remquo_domain()
		{
			int quotient = 0;
			return ccm::remquo(Limits::infinity(), T(1), &quotient);
		}

		static constexpr T remainder_domain()
		{
			return ccm::remainder(T(1), T(0));
		}

		static constexpr T logb_pole()
		{
			return ccm::logb(T(0));
		}

		static constexpr T fdim_overflow()
		{
			return ccm::fdim(Limits::max(), -Limits::max());
		}

		static constexpr T hypot_overflow()
		{
			return ccm::hypot(Limits::max(), Limits::max());
		}

		static constexpr T hypot_tiny()
		{
			return ccm::hypot(Limits::denorm_min(), Limits::denorm_min());
		}

		static constexpr T scale_overflow()
		{
			return ccm::scalbn(Limits::max(), 1);
		}

		static constexpr T scale_tiny()
		{
			return ccm::ldexp(3 * Limits::denorm_min(), -1);
		}

		static constexpr T next_overflow()
		{
			return ccm::nextafter(Limits::max(), Limits::infinity());
		}

		static constexpr T next_zero()
		{
			return ccm::nexttoward(Limits::denorm_min(), 0.0L);
		}

		// GCC rejects local lambda function pointers as template arguments here in C++17.
		static constexpr bool check()
		{
			static_assert(can_evaluate<sqrt_domain>(0) == permissive);
			static_assert(can_evaluate<fmod_domain>(0) == permissive);
			static_assert(can_evaluate<remainder_domain>(0) == permissive);
			static_assert(can_evaluate<remquo_domain>(0) == permissive);
			static_assert(can_evaluate<logb_pole>(0) == permissive);
			static_assert(can_evaluate<fdim_overflow>(0) == permissive);
			static_assert(can_evaluate<hypot_overflow>(0) == permissive);
			static_assert(can_evaluate<hypot_tiny>(0) == permissive);
			static_assert(can_evaluate<scale_overflow>(0) == permissive);
			static_assert(can_evaluate<scale_tiny>(0) == permissive);
			static_assert(can_evaluate<next_overflow>(0) == permissive);
			static_assert(can_evaluate<next_zero>(0) == permissive);

			constexpr T tiny = Limits::denorm_min();
			static_assert(ccm::ldexp(2 * tiny, -1) == tiny);
			static_assert(ccm::scalbln(2 * tiny, -1L) == tiny);
			static_assert(ccm::hypot(3 * tiny, 4 * tiny) == 5 * tiny);
			static_assert(ccm::nextafter(tiny, tiny) == tiny);
			static_assert(ccm::nextup(T(0)) == tiny);
			static_assert(ccm::fdim(Limits::infinity(), -Limits::max()) == Limits::infinity());
			static_assert(ccm::rint(Limits::infinity()) == Limits::infinity());
			static_assert(ccm::sqrt(T(-0.0)) == T(0));
			constexpr T nan = Limits::quiet_NaN();
			static_assert(ccm::isnan(ccm::remainder(nan, T(0))));
			static_assert(ccm::isnan(ccm::fmod(T(0), nan)));
			static_assert(ccm::fmod(tiny, tiny) == T(0));
			static_assert(ccm::remainder(tiny, tiny) == T(0));
			static_assert(ccm::isnan(ccm::hypot(nan, T(1))));
			static_assert(ccm::logb(tiny) == Limits::min_exponent - Limits::digits);
			static_assert(ccm::ilogb(tiny) == Limits::min_exponent - Limits::digits);
			static_assert(ccm::hypot(tiny, 2 * tiny, 2 * tiny) == 3 * tiny);

			constexpr int mode = ccm::_internal::support::fenv::constant_eval_rounding_mode();
			static_assert(ccm::hypot(tiny, tiny, T{1}) == (mode == CCM_FE_UPWARD ? T{1} + Limits::epsilon() : T{1}));
#if !defined(CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS) && defined(CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED)
			constexpr T overflow = mode == CCM_FE_DOWNWARD || mode == CCM_FE_TOWARDZERO ? Limits::max() : Limits::infinity();
			static_assert(ccm::isnan(sqrt_domain()));
			static_assert(ccm::isnan(fmod_domain()));
			static_assert(ccm::isnan(remquo_domain()));
			static_assert(ccm::isnan(remainder_domain()));
			static_assert(logb_pole() == -Limits::infinity());
			static_assert(fdim_overflow() == overflow);
			static_assert(hypot_overflow() == overflow);
			static_assert(hypot_tiny() == (mode == CCM_FE_UPWARD ? 2 * tiny : tiny));
			static_assert(scale_overflow() == overflow);
			static_assert(scale_tiny() == (mode == CCM_FE_TOWARDZERO || mode == CCM_FE_DOWNWARD ? tiny : 2 * tiny));
			static_assert(next_overflow() == Limits::infinity());
			static_assert(next_zero() == T(0));
#endif
			return true;
		}
	};

	constexpr auto fmal_invalid()
	{
		return ccm::fmal(0.0L, std::numeric_limits<long double>::infinity(), 2.0L);
	}

	constexpr auto fmal_underflow()
	{
		return ccm::fmal(std::numeric_limits<long double>::denorm_min(), 0.5L, 0.0L);
	}

	static_assert(can_evaluate<fmal_invalid>(0) == permissive);
	static_assert(can_evaluate<fmal_underflow>(0) == permissive);
	constexpr long double unit = std::numeric_limits<long double>::denorm_min();
	static_assert(ccm::fmal(2 * unit, 0.5L, -0.0L) == unit);
#if !defined(CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS) && defined(CCMATH_HAS_BUILTIN_IS_CONSTANT_EVALUATED)
	static_assert(ccm::isnan(fmal_invalid()));
	static_assert(fmal_underflow() == (ccm::_internal::support::fenv::constant_eval_rounding_mode() == CCM_FE_UPWARD ? unit : 0.0L));
#endif

	constexpr auto integer_fmod_domain()
	{
		return ccm::fmod(1, 0);
	}

	static_assert(can_evaluate<integer_fmod_domain>(0) == permissive);
	static_assert(Arithmetic<float>::check());
	static_assert(Arithmetic<double>::check());
	static_assert(Arithmetic<long double>::check());
} // namespace
