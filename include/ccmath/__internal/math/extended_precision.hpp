#pragma once

#include "../config/abi.hpp"
#include "../cpp/limits.hpp"
#include "../support/math_support.hpp"
#include "../types/number_pair.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl::extended
	{
		using Pair					= types::NumberPair<long double>;
		inline constexpr int digits = cpp::numeric_limits<long double>::digits;

		[[nodiscard]] constexpr Pair sum(long double a, long double b) noexcept
		{
			Pair parts{};
			support::two_sum(parts.hi, parts.lo, a, b);
			return parts;
		}

		[[nodiscard]] constexpr Pair add(Pair a, Pair b) noexcept
		{
			const Pair leading = sum(a.hi, b.hi);
			return sum(leading.hi, leading.lo + (a.lo + b.lo));
		}

		[[nodiscard]] constexpr Pair negate(Pair x) noexcept
		{
			return {-x.hi, -x.lo};
		}

		[[nodiscard]] constexpr Pair product(long double a, long double b) noexcept
		{
			Pair left{};
			Pair right{};
			support::veltkamp_split(left.hi, left.lo, a);
			support::veltkamp_split(right.hi, right.lo, b);

			const long double hi	= a * b;
			const long double error = ((left.hi * right.hi - hi) + left.hi * right.lo) + left.lo * right.hi;
			return {hi, error + left.lo * right.lo};
		}

		[[nodiscard]] constexpr Pair multiply(Pair a, Pair b) noexcept
		{
			const Pair leading		= product(a.hi, b.hi);
			const long double cross = a.hi * b.lo + a.lo * b.hi;
			return sum(leading.hi, leading.lo + (cross + a.lo * b.lo));
		}

		[[nodiscard]] constexpr Pair divide(Pair a, Pair b) noexcept
		{
			const long double quotient = a.hi / b.hi;
			const Pair remainder	   = add(a, multiply({-quotient, 0.0L}, b));
			return sum(quotient, (remainder.hi + remainder.lo) / b.hi);
		}
	} // namespace impl::extended

CCM_END_INTERNAL_NAMESPACE
