#include "references.hpp"

#include "gamma.hpp"
#include "rational.hpp"
#include "softfloat_reference.hpp"
#include "utils/rounding_mode.hpp"

#ifdef CCMATH_ORACLE_HAS_COREMATH
	#include <crmath.h>
#endif

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace ccm::test::oracle
{
	namespace
	{
		template <typename T>
		struct Unary
		{
			std::string_view name;
			int (*mpfr)(mpfr_ptr, mpfr_srcptr, mpfr_rnd_t);
			T (*platform)(T);
		};

		template <typename T>
		constexpr Unary<T> elementary[] = {
			{"exp", mpfr_exp, std::exp},
			{"exp2", mpfr_exp2, std::exp2},
			{"expm1", mpfr_expm1, std::expm1},
			{"log", mpfr_log, std::log},
			{"log2", mpfr_log2, std::log2},
			{"log10", mpfr_log10, std::log10},
			{"log1p", mpfr_log1p, std::log1p},
			{"sin", mpfr_sin, std::sin},
			{"cos", mpfr_cos, std::cos},
			{"tan", mpfr_tan, std::tan},
			{"asin", mpfr_asin, std::asin},
			{"acos", mpfr_acos, std::acos},
			{"atan", mpfr_atan, std::atan},
			{"cbrt", mpfr_cbrt, std::cbrt},
		};

		struct MpfrBinary
		{
			std::string_view name;
			int (*evaluate)(mpfr_ptr, mpfr_srcptr, mpfr_srcptr, mpfr_rnd_t);
		};

		constexpr MpfrBinary binary_operations[] = {
			{"pow", mpfr_pow},
			{"atan2", mpfr_atan2},
			{"hypot", mpfr_hypot},
			{"add", mpfr_add},
			{"sub", mpfr_sub},
			{"mul", mpfr_mul},
			{"div", mpfr_div},
			{"remainder", mpfr_remainder},
			{"fmod", mpfr_fmod},
			{"max", mpfr_max},
			{"min", mpfr_min},
			{"fdim", mpfr_dim},
		};

#ifdef CCMATH_ORACLE_HAS_COREMATH
		struct CoreUnary
		{
			std::string_view name;
			float (*single)(float);
			double (*wide)(double);
		};

		constexpr CoreUnary core_unary[] = {
			{"exp", cr_expf, cr_exp},
			{"exp2", cr_exp2f, cr_exp2},
			{"expm1", cr_expm1f, cr_expm1},
			{"log", cr_logf, cr_log},
			{"log2", cr_log2f, cr_log2},
			{"log10", cr_log10f, cr_log10},
			{"log1p", cr_log1pf, cr_log1p},
			{"sin", cr_sinf, cr_sin},
			{"cos", cr_cosf, cr_cos},
			{"tan", cr_tanf, cr_tan},
			{"asin", cr_asinf, cr_asin},
			{"acos", cr_acosf, cr_acos},
			{"atan", cr_atanf, cr_atan},
			{"cbrt", cr_cbrtf, cr_cbrt},
		};

		struct CoreBinary
		{
			std::string_view name;
			float (*single)(float, float);
			double (*wide)(double, double);
		};

		constexpr CoreBinary core_binary[] = {
			{"pow", cr_powf, cr_pow},
			{"atan2", cr_atan2f, cr_atan2},
			{"hypot", cr_hypotf, cr_hypot},
		};
#endif

		template <typename T>
		T platform_reference(std::string_view name, T x, T y, int exponent)
		{
			for (const auto & operation : elementary<T>)
			{
				if (name == operation.name)
				{
					return operation.platform(x);
				}
			}

			if (name == "pow")
			{
				return std::pow(x, y);
			}

			if (name == "atan2")
			{
				return std::atan2(x, y);
			}

			if (name == "hypot")
			{
				return std::hypot(x, y);
			}

			if (name == "fabs")
			{
				return std::fabs(x);
			}

			if (name == "max")
			{
				return std::fmax(x, y);
			}

			if (name == "min")
			{
				return std::fmin(x, y);
			}

			if (name == "copysign")
			{
				return std::copysign(x, y);
			}

			if (name == "nextafter")
			{
				return std::nextafter(x, y);
			}

			if (name == "nexttoward")
			{
				return std::nexttoward(x, y);
			}

			if (name == "scalbn")
			{
				return std::scalbn(x, exponent);
			}

			if (name == "ldexp")
			{
				return std::ldexp(x, exponent);
			}

			if (name == "logb")
			{
				return std::logb(x);
			}

			if (name == "frexp")
			{
				return std::frexp(x, &exponent);
			}

			if (name == "modf")
			{
				return std::modf(x, &y);
			}

			throw std::invalid_argument("Unknown platform reference: " + std::string(name));
		}

		template <typename T>
		T mpfr_neighbor(T x, T y)
		{
			if (std::isnan(x) || std::isnan(y))
			{
				return std::numeric_limits<T>::quiet_NaN();
			}

			if (x == y)
			{
				return y;
			}

			if (std::isinf(x))
			{
				return std::copysign(std::numeric_limits<T>::max(), x);
			}

			const bool upward	= x < y;
			constexpr T minimum = std::numeric_limits<T>::min();
			mpfr_t value;
			mpfr_init2(value, std::numeric_limits<T>::digits);
			mpfr_set_scalar(value, x);
			if (std::abs(x) < minimum || (std::abs(x) == minimum && upward == std::signbit(x)))
			{
				mpfr_t step;
				mpfr_init2(step, std::numeric_limits<T>::digits);
				mpfr_set_scalar(step, std::numeric_limits<T>::denorm_min());
				if (upward)
				{
					mpfr_add(value, value, step, MPFR_RNDD);
				}
				else
				{
					mpfr_sub(value, value, step, MPFR_RNDU);
				}

				mpfr_clear(step);
			}
			else if (upward)
			{
				mpfr_nextabove(value);
			}
			else
			{
				mpfr_nextbelow(value);
			}

			const T neighbor = mpfr_get_scalar<T>(value, MPFR_RNDN);
			mpfr_clear(value);
			return neighbor;
		}

		template <typename T, typename Arithmetic>
		std::optional<T> interpolation_special(T a, T b, T t, Arithmetic arithmetic)
		{
			if (std::isnan(a) || std::isnan(b) || std::isnan(t))
			{
				return std::numeric_limits<T>::quiet_NaN();
			}

			if (std::isfinite(a) && std::isfinite(b))
			{
				if (t == 0)
				{
					return a;
				}

				if (t == 1 || a == b)
				{
					return b;
				}

				if (std::isinf(t))
				{
					return b > a ? t : -t;
				}

				return std::nullopt;
			}

			if ((a <= 0 && b >= 0) || (a >= 0 && b <= 0))
			{
				return arithmetic("add", arithmetic("mul", t, b), arithmetic("mul", arithmetic("sub", static_cast<T>(1), t), a));
			}

			if (t == 1)
			{
				return b;
			}

			const T interpolated = arithmetic("add", a, arithmetic("mul", t, arithmetic("sub", b, a)));
			return (t > 1) == (b > a) ? std::max(b, interpolated) : std::min(b, interpolated);
		}
	} // namespace

	template <typename T>
	Reference<T> independent_reference(std::string_view name, T x, T y, T z, int rounding, int exponent)
	{
		if (name == "tgamma" || name == "lgamma")
		{
			const auto function = name == "tgamma" ? GammaFunction::gamma : GammaFunction::log_abs_gamma;
			return {johansson_gamma(x, function, rounding), "Johansson GMP"};
		}

		if (name == "lerp")
		{
			const auto arithmetic = [rounding](std::string_view op, T a, T b)
			{
				return softfloat_evaluate(op, a, b, T{}, rounding);
			};

			if (const auto special = interpolation_special(x, y, z, arithmetic))
			{
				return {*special, "SoftFloat"};
			}

			const auto rational = [](T input) -> mpq_class
			{
				const auto magnitude = exact_magnitude(input);
				return input < 0 ? -magnitude : magnitude;
			};

			const auto weight	  = rational(z);
			const mpq_class value = (1 - weight) * rational(x) + weight * rational(y);
			return {value == 0 && rounding == FE_DOWNWARD ? -T{} : round_rational<T>(value, rounding), "GMP"};
		}

		if (name == "sqrt" || name == "fma" || name == "remainder" || name == "fmod" || name == "add" || name == "sub" || name == "mul" || name == "div" ||
			name == "fdim" || name == "floor" || name == "ceil" || name == "trunc" || name == "nearbyint" || name == "round" || name == "rint")
		{
			return {softfloat_evaluate(name, x, y, z, rounding), "SoftFloat"};
		}

		const ScopedRoundingMode scope(rounding);
		if (!scope.active())
		{
			throw std::runtime_error("Cannot set reference rounding mode");
		}

#ifdef CCMATH_ORACLE_HAS_COREMATH
	#if LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384
		if constexpr (std::is_same_v<T, long double>)
		{
			if (name == "pow")
			{
				return {cr_powl(x, y), "CORE-MATH"};
			}
		}
	#endif

		if constexpr (std::numeric_limits<T>::digits <= 53)
		{
			for (const auto & op : core_unary)
			{
				if (op.name == name)
				{
					if constexpr (std::is_same_v<T, float>)
					{
						return {op.single(x), "CORE-MATH"};
					}
					else
					{
						return {op.wide(static_cast<double>(x)), "CORE-MATH"};
					}
				}
			}

			for (const auto & op : core_binary)
			{
				if (op.name == name)
				{
					if constexpr (std::is_same_v<T, float>)
					{
						return {op.single(x, y), "CORE-MATH"};
					}
					else
					{
						return {op.wide(static_cast<double>(x), static_cast<double>(y)), "CORE-MATH"};
					}
				}
			}
		}
#endif

		return {platform_reference(name, x, y, exponent), "platform libm"};
	}

	template <typename T>
	T mpfr_reference(std::string_view name, T x, T y, T z, int rounding, int exponent, mpfr_prec_t precision)
	{
		if (name == "nextafter" || name == "nexttoward")
		{
			return mpfr_neighbor(x, y);
		}

		if (name == "lerp")
		{
			const auto arithmetic = [rounding](std::string_view op, T a, T b)
			{
				return mpfr_reference(op, a, b, T{}, rounding);
			};

			if (const auto special = interpolation_special(x, y, z, arithmetic))
			{
				return *special;
			}
		}

		const bool ternary = name == "fma" || name == "lerp";
		if (ternary)
		{
			constexpr mpfr_prec_t exact_bits = 3 * (std::numeric_limits<T>::max_exponent + std::numeric_limits<T>::digits);
			precision						 = std::max(precision, exact_bits);
		}

		// Scratch only grows. Keep wide ternary operations from inflating later gamma calls.
		thread_local mpfr_scratch<3> ternary_scratch;
		const auto mode = fe_to_mpfr_rounding(rounding);
		auto & scratch	= ternary ? ternary_scratch : thread_scratch<3>();
		scratch.ensure(std::max<mpfr_prec_t>(precision, std::numeric_limits<T>::digits));
		mpfr_ptr a	   = scratch.in[0];
		mpfr_ptr b	   = scratch.in[1];
		mpfr_ptr c	   = scratch.in[2];
		mpfr_ptr value = scratch.out;
		mpfr_set_scalar(a, x);
		mpfr_set_scalar(b, y);
		mpfr_set_scalar(c, z);

		for (const auto & operation : elementary<T>)
		{
			if (name == operation.name)
			{
				operation.mpfr(value, a, mode);
				return mpfr_get_scalar<T>(value, mode);
			}
		}

		for (const auto & operation : binary_operations)
		{
			if (name == operation.name)
			{
				operation.evaluate(value, a, b, mode);
				return mpfr_get_scalar<T>(value, mode);
			}
		}

		if (name == "tgamma")
		{
			mpfr_gamma(value, a, mode);
		}
		else if (name == "lgamma")
		{
			int sign = 0;
			mpfr_lgamma(value, &sign, a, mode);
		}
		else if (name == "sqrt")
		{
			mpfr_sqrt(value, a, mode);
		}
		else if (name == "fma")
		{
			mpfr_fma(value, a, b, c, mode);
		}
		else if (name == "lerp")
		{
			mpfr_sub(value, b, a, mode);
			mpfr_fma(value, c, value, a, mode);
		}
		else if (name == "fabs")
		{
			mpfr_abs(value, a, mode);
		}
		else if (name == "copysign")
		{
			mpfr_setsign(value, a, std::signbit(y), mode);
		}
		else if (name == "floor")
		{
			mpfr_floor(value, a);
		}
		else if (name == "ceil")
		{
			mpfr_ceil(value, a);
		}
		else if (name == "trunc")
		{
			mpfr_trunc(value, a);
		}
		else if (name == "round")
		{
			mpfr_round(value, a);
		}
		else if (name == "nearbyint" || name == "rint")
		{
			mpfr_rint(value, a, mode);
		}
		else if (name == "scalbn" || name == "ldexp")
		{
			mpfr_mul_2si(value, a, exponent, mode);
		}
		else if (name == "modf")
		{
			if (std::isinf(x))
			{
				return std::copysign(T{}, x);
			}

			mpfr_frac(value, a, mode);
		}
		else if (name == "frexp")
		{
			mpfr_exp_t power = 0;
			mpfr_frexp(&power, value, a, mode);
		}
		else if (name == "logb")
		{
			if (x == 0)
			{
				return -std::numeric_limits<T>::infinity();
			}

			if (!std::isfinite(x))
			{
				return std::abs(x);
			}

			return static_cast<T>(mpfr_get_exp(a) - 1);
		}
		else
		{
			throw std::invalid_argument("Unknown MPFR reference: " + std::string(name));
		}

		return mpfr_get_scalar<T>(value, mode);
	}

	template <typename T>
	Majority<T> compare_references(std::string_view name, T actual, T mpfr, Reference<T> independent, T x, T y, T z, int rounding)
	{
		const auto vote = majority(actual, mpfr, independent.value);
		if (vote.agreement == Agreement::unanimous || vote.agreement == Agreement::references)
		{
			return vote;
		}

		thread_local std::set<std::pair<std::string, Agreement>> reported;
		if (!vote.expected || reported.emplace(name, vote.agreement).second)
		{
			std::ostringstream message;
			message << name << " precision=" << std::numeric_limits<T>::digits << " rounding=" << rounding << std::hexfloat << " x=" << x << " y=" << y
					<< " z=" << z << " actual=" << actual << " MPFR=" << mpfr << ' ' << independent.source << '=' << independent.value;
			if (vote.expected)
			{
				message << " majority=" << *vote.expected;
			}
			else
			{
				message << " unresolved (no majority)";
			}

			std::cerr << message.str() << '\n';
		}

		return vote;
	}

	template Reference<float> independent_reference(std::string_view, float, float, float, int, int);
	template float mpfr_reference(std::string_view, float, float, float, int, int, mpfr_prec_t);
	template Majority<float> compare_references(std::string_view, float, float, Reference<float>, float, float, float, int);

	template Reference<double> independent_reference(std::string_view, double, double, double, int, int);
	template double mpfr_reference(std::string_view, double, double, double, int, int, mpfr_prec_t);
	template Majority<double> compare_references(std::string_view, double, double, Reference<double>, double, double, double, int);

	template Reference<long double> independent_reference(std::string_view, long double, long double, long double, int, int);
	template long double mpfr_reference(std::string_view, long double, long double, long double, int, int, mpfr_prec_t);
	template Majority<long double> compare_references(std::string_view, long double, long double, Reference<long double>, long double, long double, long double,
													  int);
} // namespace ccm::test::oracle
