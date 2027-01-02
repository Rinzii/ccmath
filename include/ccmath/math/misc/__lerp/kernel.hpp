#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/cpp/limits.hpp"
#include "../../../__internal/cpp/type_traits.hpp"
#include "../../../__internal/predef/attributes/always_inline.hpp"
#include "../../../__internal/support/fp/directional_rounding_utils.hpp"
#include "../../../__internal/support/fp/fma.hpp"
#include "../../../__internal/support/fp/range_result.hpp"
#include "../../../__internal/support/is_constant_evaluated.hpp"
#include "../../../__internal/support/math_support.hpp"
#include "../../../__internal/types/dyadic_float.hpp"
#include "../../compare/__isnan/kernel.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace gen
	{
		template <typename T>
		[[nodiscard]] constexpr T lerp_half(T value) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			Bits bits{value};
			const auto exponent = bits.get_biased_exponent();
			if (exponent > 1)
			{
				bits.set_biased_exponent(static_cast<typename Bits::storage_type>(exponent - 1));
				return bits.get_val();
			}

			const auto mantissa	 = bits.get_explicit_mantissa();
			const auto truncated = Bits::create_value(bits.sign(), 0, mantissa >> 1);
			return support::fp::round_significand<false, false>(truncated, (mantissa & 1U) != 0, false, false);
		}

		template <typename T>
		[[nodiscard]] constexpr T lerp_wide(T a, T b, T t) noexcept
		{
			using types::quick_add;
			using types::quick_mul;

			using Bits				 = support::fp::FPBits<T>;
			constexpr int precision	 = ((2 * cpp::numeric_limits<T>::digits + 4 + 63) / 64) * 64;
			using Wide				 = types::DyadicFloat<precision>;
			const auto start		 = Wide{a};
			const auto first_product = quick_mul(Wide{t}, Wide{-a});
			const auto last_product	 = quick_mul(Wide{t}, Wide{b});
			const Wide * terms[5]{&start};
			const auto insert = [](const Wide ** ordered, cpp::size_t index, const Wide & term)
			{
				while (index > 0 && term.get_unbiased_exponent() > ordered[index - 1]->get_unbiased_exponent())
				{
					ordered[index] = ordered[index - 1];
					--index;
				}

				ordered[index] = &term;
			};

			insert(terms, 1, first_product);
			insert(terms, 2, last_product);
			const auto interpolated = quick_add(quick_add(*terms[0], *terms[1]), *terms[2]);
			int mode				= support::fenv::get_rounding_mode();
			if (interpolated.mantissa.is_zero())
			{
				return Bits::zero(mode == CCM_FE_DOWNWARD ? types::Sign::NEG : types::Sign::POS).get_val();
			}

			const T candidate  = interpolated.template generic_as<T, false>();
			const bool nearest = mode == CCM_FE_TONEAREST;
			if (nearest && Bits{candidate}.abs().uintval() < Bits{cpp::numeric_limits<T>::max()}.uintval())
			{
				return candidate;
			}

			const auto sign			= interpolated.sign;
			const T rounded			= Bits{candidate}.is_inf() ? Bits::max_normal(sign).get_val() : candidate;
			constexpr T half_binade = cpp::numeric_limits<T>::max() / (2 - cpp::numeric_limits<T>::epsilon());
			const T boundary		= nearest ? (sign.is_neg() ? -half_binade : half_binade) : rounded;

			const Wide neg_boundary{-boundary};
			const Wide neg_half_rounded{nearest ? -rounded / 2 : T{}};
			insert(terms, 3, neg_boundary);
			insert(terms, 4, neg_half_rounded);

			Wide distance{};

			for (const auto * term : terms)
			{
				if (term->mantissa.is_zero())
				{
					continue;
				}

				if (!distance.mantissa.is_zero() && distance.get_unbiased_exponent() >= term->get_unbiased_exponent() + 3)
				{
					break;
				}

				distance = quick_add(distance, *term);
			}

			if (nearest)
			{
				const bool beyond = distance.mantissa.is_zero() || distance.sign == sign;
				return beyond ? Bits::inf(sign).get_val() : rounded;
			}

			const bool away = mode == (sign.is_neg() ? CCM_FE_DOWNWARD : CCM_FE_UPWARD);
			if (!distance.mantissa.is_zero() && away == (distance.sign == sign))
			{
				return Bits{rounded}.step_magnitude(away).get_val();
			}

			return rounded;
		}

		template <typename T, T (*Fused)(T, T, T) = support::fp::generic_fma<T>>
		[[nodiscard]] CCM_ALWAYS_INLINE constexpr T lerp_gen(T a, T b, T t) noexcept
		{
			using Bits = support::fp::FPBits<T>;
			const Bits first{a};
			const Bits last{b};
			constexpr auto half_max = Bits{cpp::numeric_limits<T>::max() / 2}.uintval();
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

				if constexpr (cpp::is_same_v<T, float>)
				{
					using DoubleBits			 = support::fp::FPBits<double>;
					const double base			 = from;
					const double weighted_target = static_cast<double>(weight) * to;
					const double weighted_base	 = weight * base;

					const bool combine_products =
						Bits{weight}.abs().get_val() > 0.5F || DoubleBits{weighted_target}.abs().get_val() < DoubleBits{base}.abs().get_val() / 2;
					const double interpolated = combine_products ? base + (weighted_target - weighted_base) : (base + weighted_target) - weighted_base;

					if (DoubleBits{interpolated}.abs().get_val() >= cpp::numeric_limits<T>::max())
					{
						return lerp_wide(a, b, t);
					}

					x = static_cast<T>(interpolated);
				}
				else
				{
					const T anchor = scale ? lerp_half(from) : from;
					const T target = scale ? lerp_half(to) : to;
					if (!crosses_zero && Bits{to}.abs().uintval() == Bits::max_normal().uintval() && Bits{weight}.abs().get_val() <= 1 &&
						!support::fenv::rounding_mode_is_round_to_nearest())
					{
						return lerp_wide(a, b, t);
					}

					T delta{};
					T residual{};
					if (Bits{target}.abs().uintval() >= Bits{anchor}.abs().uintval())
					{
						support::fast_two_sum(delta, residual, target, -anchor);
					}
					else
					{
						support::fast_two_sum(delta, residual, -anchor, target);
					}

					x = Fused(weight, delta, anchor);
					if (residual != 0 && Bits{x}.abs().uintval() < Bits::max_normal().uintval())
					{
						if (!support::fenv::rounding_mode_is_round_to_nearest())
						{
							return lerp_wide(a, b, t);
						}

						const T leading_term = x;
						if (Bits{x}.is_subnormal() && Bits{anchor}.abs().get_val() <= 1 && Bits{weight}.abs().get_val() <= 2)
						{
							constexpr T lift	  = 1 / cpp::numeric_limits<T>::min();
							const T lifted_weight = weight * lift;
							const T leading		  = Fused(lifted_weight, delta, anchor * lift);
							x					  = Fused(lifted_weight, residual, leading) * cpp::numeric_limits<T>::min();
						}
						else
						{
							x = Fused(weight, residual, x);
						}

						if (x != leading_term && Bits{residual}.sign() != Bits{delta}.sign())
						{
							return lerp_wide(a, b, t);
						}
					}

					if (scale && (!support::is_constant_evaluated() || Bits{x}.abs().uintval() <= half_max))
					{
						x *= 2;
					}
				}
			}
			else
			{
				x = support::fp::deterministic_result(a + t * (b - a), a, b, t);
			}

			if (finite && Bits{x}.abs().uintval() > half_max)
			{
				x = lerp_wide(a, b, t);
			}

			// MSVC can lower the clamp to min/max instructions that select b on a zero tie.
			if (last.is_zero() && Bits{x}.is_zero())
			{
				return x;
			}

			const bool increasing = b > a;
			if (finite && ((t > 0) == increasing ? x < a : x > a))
			{
				return a;
			}

			if ((t > 1) == increasing)
			{
				return b <= x ? x : b;
			}

			return x <= b ? x : b;
		}
	} // namespace gen

CCM_END_INTERNAL_NAMESPACE
