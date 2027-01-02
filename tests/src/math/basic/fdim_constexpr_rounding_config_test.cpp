#include "ccmath/math/basic/fdim.hpp"
#include "ccmath/math/compare/signbit.hpp"

#include <limits>

template <typename T>
void check_fdim_rounding()
{
	using Limits			  = std::numeric_limits<T>;
	constexpr int mode		  = ccm::_internal::support::fenv::constant_eval_rounding_mode();
	constexpr bool round_down = mode == CCM_FE_DOWNWARD || mode == CCM_FE_TOWARDZERO;
	constexpr T epsilon		  = Limits::epsilon();
	constexpr T small		  = epsilon / 8;
	constexpr T below_one	  = round_down ? T{1} - epsilon / 2 : T{1};
	constexpr T above_one	  = mode == CCM_FE_UPWARD ? T{1} + epsilon : T{1};
	static_assert(ccm::fdim(T{1}, small) == below_one);
	static_assert(ccm::fdim(-small, -T{1}) == below_one);
	static_assert(ccm::fdim(T{1}, -small) == above_one);
	static_assert(ccm::fdim(small, -T{1}) == above_one);
	static_assert(ccm::fdim(T{1}, Limits::denorm_min()) == below_one);
	static_assert(ccm::fdim(T{1}, -Limits::denorm_min()) == above_one);
	static_assert(ccm::fdim(Limits::infinity(), T{1}) == Limits::infinity());
	static_assert(ccm::fdim(T{1}, -Limits::infinity()) == Limits::infinity());

	constexpr auto positive_zero = [](T value)
	{
		return value == T{0} && !ccm::signbit(value);
	};
	static_assert(positive_zero(ccm::fdim(-T{0}, T{0})));
	static_assert(positive_zero(ccm::fdim(T{0}, -T{0})));
	static_assert(positive_zero(ccm::fdim(-T{1}, T{1})));
	static_assert(ccm::fdim(Limits::min(), Limits::min() - Limits::denorm_min()) == Limits::denorm_min());

	constexpr T max = Limits::max();
	constexpr T ulp = max / (T{2} - epsilon) * epsilon;
	static_assert(ccm::fdim(max, T{1}) == (round_down ? max - ulp : max));
	static_assert(ccm::fdim(max - ulp, -ulp) == max);
#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	static_assert(ccm::fdim(max, -T{1}) == (mode == CCM_FE_UPWARD ? Limits::infinity() : max));
	static_assert(ccm::fdim(max, -max) == (round_down ? max : Limits::infinity()));
#endif
}

int main()
{
	check_fdim_rounding<float>();
	check_fdim_rounding<double>();
	check_fdim_rounding<long double>();
	return 0;
}
