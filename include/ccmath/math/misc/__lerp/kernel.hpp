#pragma once

#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/support/fp/fma.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/math_support.hpp"
#include "../../compare/__isnan/kernel.hpp"

#include <limits>
#include <type_traits>

namespace ccm::_internal::gen
{
	template <typename T>
	[[nodiscard]] CCM_ALWAYS_INLINE constexpr T lerp_fma(T weight, T delta, T base) noexcept
	{
		if constexpr (builtin::runtime_builtin_fma_enabled && builtin::has_runtime_fma<T> && builtin::runtime_builtin_fma_long_double_supported<T> &&
					  !support::fp::deterministic_math)
		{
			if (!support::is_constant_evaluated())
			{
				const T fused = builtin::fma_rt(weight, delta, base);
				if (builtin::runtime_builtin_fma_trusted<T> || !support::fp::FPBits<T>{fused}.is_subnormal())
				{
					return fused;
				}
			}
		}

		return support::fp::dispatch_fma(weight, delta, base);
	}

	template <typename T, T (*Fused)(T, T, T) = support::fp::generic_fma<T>>
	[[nodiscard]] CCM_ALWAYS_INLINE constexpr T lerp_gen(T a, T b, T t) noexcept
	{
		using Bits = support::fp::FPBits<T>;
		const Bits first{a};
		const Bits last{b};
		constexpr auto half_max = Bits{std::numeric_limits<T>::max() / 2}.uintval();
		const bool crosses_zero = first.sign() != last.sign() || first.is_zero() || last.is_zero();
		const bool finite		= first.is_finite() && last.is_finite();
		const bool scale		= (first.abs().uintval() > half_max || last.abs().uintval() > half_max) && crosses_zero;

		if (isnan_gen(a) || isnan_gen(b) || isnan_gen(t))
		{
			if constexpr (support::fp::deterministic_math)
			{
				return support::fp::nan_from_inputs(a, b, t);
			}
			else
			{
				return a + b + t;
			}
		}

		if (finite && Bits{t}.is_inf())
		{
			return a == b ? b : (b > a ? t : -t);
		}

		if (!finite && crosses_zero)
		{
			return support::fp::deterministic_result(t * b + (1 - t) * a, a, b, t);
		}

		if (t == 0 && finite)
		{
			return a;
		}

		if (t == 1 || (finite && a == b))
		{
			return b;
		}

		T x{};
		if (finite)
		{
			const bool reverse{t > 0.5 && t <= 2};
			const T from{reverse ? b : a};
			const T to{reverse ? a : b};
			const T weight{reverse ? 1 - t : t};
			if constexpr (std::is_same_v<T, float>)
			{
				const double base	= from;
				const double target = to;
				const double factor = weight;
				x = static_cast<T>(factor < -0.5 || factor > 0.5 ? base + factor * (target - base) : (base + factor * target) - factor * base);
			}
			else
			{
				const T anchor = scale ? from / 2 : from;
				T delta{};
				T residual{};
				support::two_sum(delta, residual, scale ? to / 2 : to, -anchor);

				x = Fused(weight, delta, anchor);
				if (residual != 0 && Bits{x}.is_finite())
				{
					if (Bits{x}.is_subnormal() && Bits{anchor}.abs().get_val() <= 1 && Bits{weight}.abs().get_val() <= 2)
					{
						constexpr T lift	  = 1 / std::numeric_limits<T>::min();
						const T lifted_weight = weight * lift;
						const T leading		  = Fused(lifted_weight, delta, anchor * lift);
						x					  = Fused(lifted_weight, residual, leading) * std::numeric_limits<T>::min();
					}
					else
					{
						x = Fused(weight, residual, x);
					}
				}

				if (scale)
				{
					x *= 2;
				}
			}
		}
		else
		{
			x = support::fp::deterministic_result(a + t * (b - a), a, b, t);
		}

		// MSVC can lower the clamp to min/max instructions that select b on a zero tie.
		if (last.is_zero() && Bits{x}.is_zero())
		{
			return x;
		}

		if ((t > 1) == (b > a))
		{
			return b <= x ? x : b;
		}

		return x <= b ? x : b;
	}
} // namespace ccm::_internal::gen
