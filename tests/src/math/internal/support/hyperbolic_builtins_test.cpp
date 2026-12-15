#include "ccmath/math/hyper/__acosh/builtin.hpp"
#include "ccmath/math/hyper/__asinh/builtin.hpp"
#include "ccmath/math/hyper/__atanh/builtin.hpp"
#include "ccmath/math/hyper/__cosh/builtin.hpp"
#include "ccmath/math/hyper/__sinh/builtin.hpp"
#include "ccmath/math/hyper/__tanh/builtin.hpp"

#include <gtest/gtest.h>

namespace
{
	namespace builtin = ccm::_internal::builtin;

	template <typename T>
	void check_hyperbolic_builtins()
	{
		constexpr T zero = 0;
		constexpr T one	 = 1;

		if constexpr (builtin::has_constexpr_acosh<T>)
		{
			static_assert(builtin::acosh_ct(one) == zero);
		}

		if constexpr (builtin::has_runtime_acosh<T>)
		{
			EXPECT_EQ(builtin::acosh_rt(one), zero);
		}

		if constexpr (builtin::has_constexpr_asinh<T>)
		{
			static_assert(builtin::asinh_ct(zero) == zero);
		}

		if constexpr (builtin::has_runtime_asinh<T>)
		{
			EXPECT_EQ(builtin::asinh_rt(zero), zero);
		}

		if constexpr (builtin::has_constexpr_atanh<T>)
		{
			static_assert(builtin::atanh_ct(zero) == zero);
		}

		if constexpr (builtin::has_runtime_atanh<T>)
		{
			EXPECT_EQ(builtin::atanh_rt(zero), zero);
		}

		if constexpr (builtin::has_constexpr_cosh<T>)
		{
			static_assert(builtin::cosh_ct(zero) == one);
		}

		if constexpr (builtin::has_runtime_cosh<T>)
		{
			EXPECT_EQ(builtin::cosh_rt(zero), one);
		}

		if constexpr (builtin::has_constexpr_sinh<T>)
		{
			static_assert(builtin::sinh_ct(zero) == zero);
		}

		if constexpr (builtin::has_runtime_sinh<T>)
		{
			EXPECT_EQ(builtin::sinh_rt(zero), zero);
		}

		if constexpr (builtin::has_constexpr_tanh<T>)
		{
			static_assert(builtin::tanh_ct(zero) == zero);
		}

		if constexpr (builtin::has_runtime_tanh<T>)
		{
			EXPECT_EQ(builtin::tanh_rt(zero), zero);
		}
	}
} // namespace

TEST(CcmathInternalSupportTests, HyperbolicBuiltins)
{
	check_hyperbolic_builtins<float>();
	check_hyperbolic_builtins<double>();
	check_hyperbolic_builtins<long double>();
}
