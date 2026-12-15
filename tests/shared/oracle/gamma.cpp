#include "gamma.hpp"

#include <gmpxx.h>

#include <algorithm>
#include <cfenv>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>

namespace ccm::test::oracle
{
	namespace
	{
		mpq_class ratio(const mpz_class & numerator, const mpz_class & denominator)
		{
			mpq_class value{numerator, denominator};
			value.canonicalize();
			return value;
		}

		template <typename T>
		mpq_class exact_magnitude(T x)
		{
			int exponent		  = 0;
			T fraction			  = std::frexp(std::abs(x), &exponent);
			mpz_class significand = 0;
			while (fraction != 0)
			{
				fraction		 = std::ldexp(fraction, 16);
				const auto digit = static_cast<unsigned long>(fraction);
				significand		 = (significand << 16) + digit;
				fraction -= static_cast<T>(digit);
				exponent -= 16;
			}

			mpq_class value{significand};
			if (exponent < 0)
			{
				return value >> -exponent;
			}

			return value << exponent;
		}

		int binary_exponent(const mpq_class & x)
		{
			const int exponent	   = static_cast<int>(mpz_sizeinbase(x.get_num_mpz_t(), 2)) - static_cast<int>(mpz_sizeinbase(x.get_den_mpz_t(), 2));
			const mpq_class scaled = exponent < 0 ? mpq_class{x << -exponent} : mpq_class{x >> exponent};
			return scaled < 1 ? exponent - 1 : exponent;
		}

		template <typename T>
		T round_rational(const mpq_class & x, int mode)
		{
			if (x == 0)
			{
				return T{};
			}

			using Limits		= std::numeric_limits<T>;
			const bool negative = x < 0;
			const bool away		= mode == (negative ? FE_DOWNWARD : FE_UPWARD);
			mpq_class magnitude = abs(x);
			const int exponent	= binary_exponent(magnitude);
			const int shift		= std::max(exponent + 1, Limits::min_exponent) - Limits::digits;
			if (shift < 0)
			{
				magnitude <<= -shift;
			}
			else
			{
				magnitude >>= shift;
			}

			mpz_class significand, remainder;
			mpz_fdiv_qr(significand.get_mpz_t(), remainder.get_mpz_t(), magnitude.get_num_mpz_t(), magnitude.get_den_mpz_t());
			const int midpoint = cmp(2 * remainder, magnitude.get_den());
			if ((away && remainder != 0) || (mode == FE_TONEAREST && (midpoint > 0 || (midpoint == 0 && mpz_odd_p(significand.get_mpz_t())))))
			{
				++significand;
			}

			if (exponent >= Limits::max_exponent || (shift == Limits::max_exponent - Limits::digits && mpz_tstbit(significand.get_mpz_t(), Limits::digits)))
			{
				const T overflow = away || mode == FE_TONEAREST ? Limits::infinity() : Limits::max();
				return negative ? -overflow : overflow;
			}

			T rounded{};
			for (int bit = Limits::digits; bit >= 0; --bit)
			{
				rounded = 2 * rounded + static_cast<T>(mpz_tstbit(significand.get_mpz_t(), bit));
			}

			rounded = std::ldexp(rounded, shift);
			return negative ? -rounded : rounded;
		}

		struct Bounds
		{
			mpz_class lower;
			mpz_class upper;
		};

		Bounds operator+(const Bounds & a, const Bounds & b)
		{
			return {a.lower + b.lower, a.upper + b.upper};
		}

		Bounds operator-(const Bounds & a, const Bounds & b)
		{
			return {a.lower - b.upper, a.upper - b.lower};
		}

		mpz_class floor_div(const mpz_class & numerator, const mpz_class & denominator)
		{
			mpz_class quotient;
			mpz_fdiv_q(quotient.get_mpz_t(), numerator.get_mpz_t(), denominator.get_mpz_t());
			return quotient;
		}

		Bounds scale(const Bounds & x, const mpq_class & factor)
		{
			const mpz_class & low  = factor < 0 ? x.upper : x.lower;
			const mpz_class & high = factor < 0 ? x.lower : x.upper;
			return {floor_div(low * factor.get_num(), factor.get_den()), -floor_div(-high * factor.get_num(), factor.get_den())};
		}

		Bounds divide_positive(const Bounds & x, unsigned long divisor)
		{
			return {x.lower / divisor, (x.upper + divisor - 1) / divisor};
		}

		std::vector<mpq_class> stirling_coefficients(unsigned long count)
		{
			std::vector<mpq_class> bernoulli(count + 1);
			for (unsigned long n = 1; n <= count; ++n)
			{
				const unsigned long m = 2 * n;
				mpq_class sum		  = ratio(m - 1, 2);
				for (unsigned long k = 1; k < n; ++k)
				{
					mpz_class binomial;
					mpz_bin_uiui(binomial.get_mpz_t(), m + 1, 2 * k);
					sum -= binomial * bernoulli[k];
				}

				bernoulli[n] = sum / (m + 1);
			}

			for (unsigned long n = 1; n <= count; ++n)
			{
				bernoulli[n] /= (2 * n) * (2 * n - 1);
			}

			return bernoulli;
		}

		class GammaSeries
		{
			unsigned long bits;
			mpz_class unit;
			Bounds one;
			Bounds log_two;
			Bounds pi;
			Bounds half_log_two_pi;
			std::vector<mpq_class> coefficients;

			Bounds multiply_positive(const Bounds & a, const Bounds & b) const
			{
				return {(a.lower * b.lower) >> bits, (a.upper * b.upper + unit - 1) >> bits};
			}

			Bounds odd_series(const mpq_class & x, bool alternating) const
			{
				Bounds power		= scale(one, x);
				const Bounds square = multiply_positive(power, power);
				Bounds sum			= power;
				for (unsigned long n = 1;; ++n)
				{
					power			  = multiply_positive(power, square);
					const Bounds term = divide_positive(power, 2 * n + 1);
					if (term.upper <= 1)
					{
						return {sum.lower - 1, sum.upper + 2};
					}

					sum = alternating && n % 2 != 0 ? sum - term : sum + term;
				}
			}

			Bounds logarithm(mpq_class x) const
			{
				const int exponent = binary_exponent(x);
				if (exponent < 0)
				{
					x <<= -exponent;
				}
				else
				{
					x >>= exponent;
				}

				const Bounds reduced = odd_series((x - 1) / (x + 1), false);
				return scale(log_two, exponent) + scale(reduced, 2);
			}

			Bounds logarithm(const Bounds & x) const
			{
				return {logarithm(ratio(x.lower, unit)).lower, logarithm(ratio(x.upper, unit)).upper};
			}

			Bounds log_sin_over_pi(const mpq_class & distance) const
			{
				const Bounds angle	= scale(pi, distance);
				const Bounds square = multiply_positive(angle, angle);
				Bounds sum			= one;
				Bounds term			= one;
				for (unsigned long n = 1;; ++n)
				{
					term = divide_positive(multiply_positive(term, square), (2 * n) * (2 * n + 1));
					if (term.upper <= 1)
					{
						return logarithm(distance) + logarithm(Bounds{sum.lower - 1, sum.upper + 1});
					}

					sum = n % 2 != 0 ? sum - term : sum + term;
				}
			}

			Bounds stirling(const mpq_class & z) const
			{
				const mpq_class inverse = 1 / z;
				const mpq_class square	= inverse * inverse;
				Bounds tail				= scale(one, coefficients.back());
				tail.lower				= std::min(tail.lower, mpz_class{0});
				tail.upper				= std::max(tail.upper, mpz_class{0});
				for (std::size_t n = coefficients.size() - 2; n != 0; --n)
				{
					tail = scale(one, coefficients[n]) + scale(tail, square);
				}

				return scale(logarithm(z), z - ratio(1, 2)) - scale(one, z) + half_log_two_pi + scale(tail, inverse);
			}

		public:
			explicit GammaSeries(unsigned long precision)
				: bits(precision),
				  unit(mpz_class{1} << bits),
				  one{unit, unit},
				  log_two(scale(odd_series(ratio(1, 3), false), 2)),
				  pi(scale(odd_series(ratio(1, 5), true), 16) - scale(odd_series(ratio(1, 239), true), 4)),
				  half_log_two_pi(scale(log_two + logarithm(pi), ratio(1, 2))),
				  coefficients(stirling_coefficients(bits / 8))
			{}

			Bounds log_gamma(const mpq_class & magnitude, const mpq_class & distance) const
			{
				const auto shift = magnitude < bits / 4 ? bits / 4 : 1UL;
				const Bounds x	 = scale(one, magnitude);
				Bounds rising	 = one;
				for (unsigned long k = 1; k < shift; ++k)
				{
					rising = multiply_positive(rising, {x.lower + k * unit, x.upper + k * unit});
				}

				const Bounds shifted = stirling(magnitude + shift) - logarithm(rising);
				if (distance != 0)
				{
					return Bounds{} - shifted - log_sin_over_pi(distance);
				}

				return shifted - logarithm(magnitude);
			}

			template <typename T>
			T rounded(const mpz_class & endpoint, GammaFunction function, bool negative, bool upper, int mode) const
			{
				if (function == GammaFunction::log_abs_gamma)
				{
					return round_rational<T>(ratio(endpoint, unit), mode);
				}

				constexpr int limit = 2 * std::numeric_limits<T>::max_exponent;
				mpz_class magnitude = abs(endpoint);
				if (magnitude > unit * limit)
				{
					magnitude = unit * limit;
				}

				unsigned long halvings = 0;
				while ((magnitude << 1) > (unit << halvings))
				{
					++halvings;
				}

				const Bounds reduced{magnitude >> halvings, (magnitude + (mpz_class{1} << halvings) - 1) >> halvings};
				Bounds exponential = one;
				Bounds term		   = one;
				for (unsigned long n = 1;; ++n)
				{
					term = divide_positive(multiply_positive(term, reduced), n);
					if (term.upper <= 1)
					{
						exponential.upper += 2;
						break;
					}

					exponential = exponential + term;
				}

				for (unsigned long n = 0; n < halvings; ++n)
				{
					exponential = multiply_positive(exponential, exponential);
				}

				const mpz_class & bound = upper != (endpoint < 0) ? exponential.upper : exponential.lower;
				mpq_class value			= endpoint < 0 ? ratio(unit, bound) : ratio(bound, unit);
				if (negative)
				{
					value = -value;
				}

				return round_rational<T>(value, mode);
			}
		};
	} // namespace

	template <typename T>
	T johansson_gamma(T x, GammaFunction function, int rounding)
	{
		constexpr T infinity = std::numeric_limits<T>::infinity();
		constexpr T nan		 = std::numeric_limits<T>::quiet_NaN();
		const bool logarithm = function == GammaFunction::log_abs_gamma;
		if (std::isnan(x))
		{
			return nan;
		}

		if (std::isinf(x))
		{
			return logarithm || x > 0 ? infinity : nan;
		}

		if (x == 0)
		{
			return logarithm ? infinity : std::copysign(infinity, x);
		}

		const mpq_class magnitude = exact_magnitude(x);
		const mpz_class integral  = magnitude.get_num() / magnitude.get_den();
		if (magnitude == integral)
		{
			if (x < 0)
			{
				return logarithm ? infinity : nan;
			}

			if (x == 1 || x == 2)
			{
				return logarithm ? T{} : static_cast<T>(1);
			}

			if (!logarithm)
			{
				if (integral > std::numeric_limits<T>::max_exponent)
				{
					return rounding == FE_DOWNWARD || rounding == FE_TOWARDZERO ? std::numeric_limits<T>::max() : infinity;
				}

				mpz_class factorial;
				mpz_fac_ui(factorial.get_mpz_t(), integral.get_ui() - 1);
				return round_rational<T>(factorial, rounding);
			}
		}

		if (!logarithm && 2 * magnitude <= 1)
		{
			const mpq_class reciprocal = (x < 0 ? -1 : 1) / magnitude;
			const T lower			   = round_rational<T>(reciprocal - 2, rounding);
			const T upper			   = round_rational<T>(reciprocal - ratio(1, 8), rounding);
			if (lower == upper)
			{
				return lower;
			}
		}

		mpq_class distance = 0;
		if (x < 0)
		{
			distance = magnitude - integral;
			if (2 * distance > 1)
			{
				distance = 1 - distance;
			}
		}

		const bool negative = x < 0 && mpz_even_p(integral.get_mpz_t());
		thread_local std::map<unsigned long, GammaSeries> series;
		for (unsigned long bits = 160; bits <= 10240; bits *= 2)
		{
			const GammaSeries & expansion = series.try_emplace(bits, bits).first->second;
			const Bounds bounds			  = expansion.log_gamma(magnitude, distance);
			const T lower				  = expansion.rounded<T>(bounds.lower, function, negative, false, rounding);
			const T upper				  = expansion.rounded<T>(bounds.upper, function, negative, true, rounding);
			if (lower == upper && std::signbit(lower) == std::signbit(upper))
			{
				return lower;
			}
		}

		throw std::runtime_error("Johansson gamma bounds do not determine rounding");
	}

	template float johansson_gamma(float, GammaFunction, int);
	template double johansson_gamma(double, GammaFunction, int);
	template long double johansson_gamma(long double, GammaFunction, int);
} // namespace ccm::test::oracle
