#pragma once

#include "../../../__internal/config/abi.hpp"
#include "../../../__internal/cpp/cstdint.hpp"
#include "../../../__internal/math/expo/exp_double_impl.hpp"
#include "../../../__internal/support/bit_cast.hpp"
#include "../../../__internal/types/double_double.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		[[nodiscard]] constexpr types::DoubleDouble logaddexp_weight(types::DoubleDouble difference, cpp::int64_t shift) noexcept
		{
			const auto k = static_cast<cpp::int64_t>((difference.hi * exp_invLn2N_dbl) - 0.5);
			const auto n = static_cast<double>(k);
			const auto r = types::two_sum(difference.hi + (n * exp_negLn2HiN_dbl), n * exp_negLn2LoN_dbl);

			const double r2		   = r.hi * r.hi;
			const double quadratic = r2 * (exp_poly_coeff_one_dbl + (r.hi * exp_poly_coeff_two_dbl));
			const double quartic   = r2 * r2 * (exp_poly_coeff_three_dbl + (r.hi * exp_poly_coeff_four_dbl));

			const auto index   = 2 * (static_cast<cpp::uint64_t>(k) % k_exp_table_n_dbl);
			const auto top	   = static_cast<cpp::uint64_t>(k + (shift * k_exp_table_n_dbl)) << (52 - k_exp_table_bits_dbl);
			const double scale = support::bit_cast<double>(exp_tab_dbl[index + 1] + top);
			const double tail  = support::bit_cast<double>(exp_tab_dbl[index]);

			const double low	  = r.lo + difference.lo + tail;
			const double residual = types::exact_fma(low, 1.0 + r.hi, quadratic + quartic);
			const auto linear	  = types::exact_mult(scale, r.hi);
			const auto weight	  = types::exact_add(scale, linear.hi);
			return types::exact_add(weight.hi, weight.lo + (linear.lo + (scale * residual)));
		}

		[[nodiscard]] constexpr types::DoubleDouble logaddexp_correction(types::DoubleDouble difference) noexcept
		{
			constexpr types::DoubleDouble ln2{0x1.62e42fefa39efp-1, 0x1.abc9e3b39803fp-56};
			if (difference.hi > -0x1p-64)
			{
				return ln2;
			}

			const auto weight = logaddexp_weight(difference, 0);
			if (weight.hi < 0x1p-64)
			{
				return weight;
			}

			const bool halve	   = weight.hi > 0.5;
			const double numerator = halve ? weight.hi - 1.0 : weight.hi;
			const auto denominator = types::exact_add(halve ? 3.0 : 2.0, weight.hi);
			const double quotient  = numerator / denominator.hi;
			const double residual  = types::exact_fma(-quotient, denominator.hi, numerator) + weight.lo - (quotient * (denominator.lo + weight.lo));
			const types::DoubleDouble z{quotient, residual / denominator.hi};
			const auto square = types::quick_mult(z, z);

			double tail = 0.0;

			for (int k = 29; k >= 9; k -= 2)
			{
				tail = (1.0 / k) + (square.hi * tail);
			}

			types::DoubleDouble series{tail, 0.0};

			for (int k = 7; k > 0; k -= 2)
			{
				const double c = 1.0 / k;
				const types::DoubleDouble coefficient{c, types::exact_fma(-c, k, 1.0) / k};
				series = types::add(coefficient, types::quick_mult(square, series));
			}

			const auto logarithm = types::quick_mult(types::DoubleDouble{2.0 * z.hi, 2.0 * z.lo}, series);
			return halve ? types::add(ln2, logarithm) : logarithm;
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE
