#include "softfloat_reference.hpp"

#include "platform.h"

#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>

extern "C" {
#include <softfloat.h>
}

namespace ccm::test::oracle
{
	namespace
	{
		std::uint_fast8_t softfloat_mode(int rounding)
		{
			switch (rounding)
			{
			case FE_TONEAREST : return softfloat_round_near_even;
			case FE_DOWNWARD  : return softfloat_round_min;
			case FE_UPWARD	  : return softfloat_round_max;
			case FE_TOWARDZERO: return softfloat_round_minMag;
			default			  : throw std::invalid_argument("Unknown rounding mode");
			}
		}

		struct ScopedSoftFloat
		{
			std::uint_fast8_t mode	= softfloat_roundingMode;
			std::uint_fast8_t flags = softfloat_exceptionFlags;

			explicit ScopedSoftFloat(int rounding)
			{
				softfloat_roundingMode	 = softfloat_mode(rounding);
				softfloat_exceptionFlags = 0;
			}

			~ScopedSoftFloat()
			{
				softfloat_exceptionFlags = flags;
				softfloat_roundingMode	 = mode;
			}
		};

		template <typename To, typename From>
		To copy_bits(const From & source)
		{
			static_assert(sizeof(To) == sizeof(From));
			To bits{};
			std::memcpy(&bits, &source, sizeof(To));
			return bits;
		}

		template <typename F>
		struct Arithmetic
		{
			F (*add)(F, F);
			F (*sub)(F, F);
			F (*mul)(F, F);
			F (*div)(F, F);
			F (*rem)(F, F);
			F (*sqrt)(F);
			F (*fma)(F, F, F);
			F (*round)(F, std::uint_fast8_t, bool);
		};

		extFloat80_t fused_multiply_add_ext80(extFloat80_t x, extFloat80_t y, extFloat80_t z)
		{
			const auto mode = softfloat_roundingMode;
			if (mode == softfloat_round_near_even)
			{
				softfloat_roundingMode = softfloat_round_odd;
			}

			const auto sum		   = f128_mulAdd(extF80_to_f128(x), extF80_to_f128(y), extF80_to_f128(z));
			softfloat_roundingMode = mode;
			return f128_to_extF80(sum);
		}

		constexpr Arithmetic<float32_t> binary32{f32_add, f32_sub, f32_mul, f32_div, f32_rem, f32_sqrt, f32_mulAdd, f32_roundToInt};
		constexpr Arithmetic<float64_t> binary64{f64_add, f64_sub, f64_mul, f64_div, f64_rem, f64_sqrt, f64_mulAdd, f64_roundToInt};
		constexpr Arithmetic<extFloat80_t> extended80{
			extF80_add, extF80_sub, extF80_mul, extF80_div, extF80_rem, extF80_sqrt, fused_multiply_add_ext80, extF80_roundToInt};
		constexpr Arithmetic<float128_t> binary128{f128_add, f128_sub, f128_mul, f128_div, f128_rem, f128_sqrt, f128_mulAdd, f128_roundToInt};

		std::uint_fast8_t integral_mode(std::string_view op)
		{
			if (op == "floor")
			{
				return softfloat_round_min;
			}

			if (op == "ceil")
			{
				return softfloat_round_max;
			}

			if (op == "trunc")
			{
				return softfloat_round_minMag;
			}

			if (op == "round")
			{
				return softfloat_round_near_maxMag;
			}

			if (op == "nearbyint" || op == "rint")
			{
				return softfloat_roundingMode;
			}

			throw std::invalid_argument("Unknown SoftFloat operation");
		}

		template <typename T, typename F>
		T evaluate(const Arithmetic<F> & arithmetic, std::string_view op, T x, T y, T z)
		{
			const F a = copy_bits<F>(x);
			const F b = copy_bits<F>(y);
			if (op == "sqrt")
			{
				return copy_bits<T>(arithmetic.sqrt(a));
			}

			if (op == "fma")
			{
				return copy_bits<T>(arithmetic.fma(a, b, copy_bits<F>(z)));
			}

			if (op == "add")
			{
				return copy_bits<T>(arithmetic.add(a, b));
			}

			if (op == "sub" || op == "fdim")
			{
				if (op == "fdim" && x <= y)
				{
					return T{};
				}

				return copy_bits<T>(arithmetic.sub(a, b));
			}

			if (op == "mul")
			{
				return copy_bits<T>(arithmetic.mul(a, b));
			}

			if (op == "div")
			{
				return copy_bits<T>(arithmetic.div(a, b));
			}

			if (op == "remainder" || op == "fmod")
			{
				const F nearest	  = arithmetic.rem(a, b);
				const T remainder = copy_bits<T>(nearest);
				if (op == "fmod" && remainder != 0 && !std::isnan(remainder) && std::signbit(remainder) != std::signbit(x))
				{
					return copy_bits<T>(arithmetic.add(nearest, copy_bits<F>(std::copysign(y, x))));
				}

				return remainder;
			}

			return copy_bits<T>(arithmetic.round(a, integral_mode(op), false));
		}
	} // namespace

	float softfloat_convert(double x, int rounding)
	{
		const ScopedSoftFloat guard(rounding);
		return copy_bits<float>(f64_to_f32(copy_bits<float64_t>(x)));
	}

	double softfloat_convert(float x, int rounding)
	{
		const ScopedSoftFloat guard(rounding);
		return copy_bits<double>(f32_to_f64(copy_bits<float32_t>(x)));
	}

	template <typename T>
	T softfloat_evaluate(std::string_view operation, T x, T y, T z, int rounding)
	{
		const ScopedSoftFloat guard(rounding);
		if constexpr (std::is_same_v<T, float>)
		{
			return evaluate(binary32, operation, x, y, z);
		}
		else if constexpr (std::numeric_limits<T>::digits == 53)
		{
			return evaluate(binary64, operation, x, y, z);
		}
		else if constexpr (std::numeric_limits<T>::digits == 64)
		{
			return evaluate(extended80, operation, x, y, z);
		}
		else
		{
			static_assert(std::numeric_limits<T>::digits == 113);
			return evaluate(binary128, operation, x, y, z);
		}
	}

	template float softfloat_evaluate(std::string_view, float, float, float, int);
	template double softfloat_evaluate(std::string_view, double, double, double, int);
	template long double softfloat_evaluate(std::string_view, long double, long double, long double, int);
} // namespace ccm::test::oracle
