// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "surface.hpp"

#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <type_traits>

#ifndef CCM_CONFIG_DETERMINISTIC
	#error "Build this test with CCM_CONFIG_DETERMINISTIC and FP contraction disabled"
#endif

namespace
{
	using Word = std::uint64_t;

	template <typename T>
	using UInt = std::conditional_t<sizeof(T) == 4, std::uint32_t, Word>;

	template <typename T>
	Word bits(const T & x)
	{
		if constexpr (std::is_integral_v<T>)
		{
			return static_cast<Word>(x);
		}
		else
		{
			UInt<T> out;
			std::memcpy(&out, &x, sizeof(x));
			return out;
		}
	}

	Word next(Word & state)
	{
		state ^= state << 13;
		state ^= state >> 7;
		state ^= state << 17;
		return state;
	}

	template <typename T>
	void sample(T & x, unsigned j, Word & state)
	{
		using U				= UInt<T>;
		constexpr U sign	= U(1) << (sizeof(T) * 8 - 1);
		constexpr U one		= U(std::numeric_limits<T>::max_exponent - 1) << (std::numeric_limits<T>::digits - 1);
		constexpr U unit	= U(1) << (std::numeric_limits<T>::digits - 1);
		constexpr U inf		= sign - unit;
		constexpr U cases[] = {
			0, 1, unit - 1, unit, unit + 1, one - 1, one, one + 1, one - unit, one + unit, inf - 1, inf, inf + 17, inf + unit / 2 + 7, inf + unit - 1};
		U raw;
		if (j < 2 * sizeof(cases) / sizeof(cases[0]))
		{
			raw = cases[j / 2] | ((j & 1U) ? sign : U(0));
		}
		else
		{
			const auto rnd = next(state);
			if (j % 3 != 0)
			{
				x = static_cast<T>(static_cast<int>(rnd & 65535U) - 32768) * (j % 3 == 1 ? T(0x1p-11) : T(0x1p-15));
				return;
			}

			raw = static_cast<U>(rnd);
		}

		// Returning through x87 ST(0) can quiet a signaling NaN.
		std::memcpy(&x, &raw, sizeof(x));
	}

	struct Column
	{
		const char * name = nullptr;
		Word checksum	  = 14695981039346656037ULL;
	};

	template <typename T>
	void run(int mode, const char * trace)
	{
		Word state				= 0x717d3327dc9da52eULL;
		constexpr int precision = std::numeric_limits<T>::digits;
		Column columns[128]{};
		unsigned count = 0;

		for (unsigned i = 0; i < 1024; ++i)
		{
			T x, y, z, w, v;
			sample(x, i, state);
			sample(y, (i * 7 + 3) % 1024, state);
			sample(z, (i * 17 + 9) % 1024, state);
			sample(w, (i * 13 + 1) % 1024, state);
			sample(v, (i * 31 + 7) % 1024, state);
			const int k = static_cast<int>(next(state) & 4095U) - 2048;
			int q		= 77;
			int e		= 77;
			T whole{};
			count		   = 0;
			const auto add = [&](const char * name, const auto & result)
			{
				if (count >= sizeof(columns) / sizeof(*columns))
				{
					std::abort();
				}

				auto & out	   = columns[count++];
				out.name	   = name;
				const Word raw = bits(result);
				out.checksum   = (out.checksum ^ raw) * 1099511628211ULL;
				if (trace && (std::strcmp(trace, name) == 0 || std::strcmp(trace, "*") == 0))
				{
					std::printf("RAW %d %d %s %u %llx %llx %llx %llx %llx %d %llx\n",
								precision,
								mode,
								name,
								i,
								static_cast<unsigned long long>(bits(x)),
								static_cast<unsigned long long>(bits(y)),
								static_cast<unsigned long long>(bits(z)),
								static_cast<unsigned long long>(bits(w)),
								static_cast<unsigned long long>(bits(v)),
								k,
								static_cast<unsigned long long>(raw));
				}
			};

			add("abs", ccm::abs(x));
			add("fabs", ccm::fabs(x));
			add("fdim", ccm::fdim(x, y));
			add("fma", ccm::fma(x, y, z));
			add("fmin", ccm::fmin(x, y));
			add("fmax", ccm::fmax(x, y));
			add("min", ccm::min(x, y));
			add("max", ccm::max(x, y));
			add("fmod", ccm::fmod(x, y));
			add("remainder", ccm::remainder(x, y));
			add("remquo", ccm::remquo(x, y, &q));
			add("remquo.out", q);
			add("isfinite", ccm::isfinite(x));
			add("isinf", ccm::isinf(x));
			add("isnan", ccm::isnan(x));
			add("isnormal", ccm::isnormal(x));
			add("signbit", ccm::signbit(x));
			add("fpclassify", ccm::fpclassify(x));
			add("isgreater", ccm::isgreater(x, y));
			add("isgreaterequal", ccm::isgreaterequal(x, y));
			add("isless", ccm::isless(x, y));
			add("islessequal", ccm::islessequal(x, y));
			add("islessgreater", ccm::islessgreater(x, y));
			add("isunordered", ccm::isunordered(x, y));
			add("exp", ccm::exp(x));
			add("exp2", ccm::exp2(x));
			add("expm1", ccm::expm1(x));
			add("log", ccm::log(x));
			add("log2", ccm::log2(x));
			add("log10", ccm::log10(x));
			add("log1p", ccm::log1p(x));
			add("copysign", ccm::copysign(x, y));
			add("frexp", ccm::frexp(x, &e));
			add("frexp.out", e);
			add("ilogb", ccm::ilogb(x));
			add("ldexp", ccm::ldexp(x, k));
			add("logb", ccm::logb(x));
			add("modf", ccm::modf(x, &whole));
			add("modf.out", whole);
			add("nextafter", ccm::nextafter(x, y));
			add("nextdown", ccm::nextdown(x));
			add("nextup", ccm::nextup(x));
			add("nexttoward", ccm::nexttoward(x, 1.0L));
			add("scalbn", ccm::scalbn(x, k));
			add("scalbln", ccm::scalbln(x, static_cast<long>(k)));
			add("acosh", ccm::acosh(x));
			add("asinh", ccm::asinh(x));
			add("atanh", ccm::atanh(x));
			add("cosh", ccm::cosh(x));
			add("sinh", ccm::sinh(x));
			add("tanh", ccm::tanh(x));
			add("erf", ccm::erf(x));
			add("erfc", ccm::erfc(x));
			add("gamma", ccm::gamma(x));
			add("tgamma", ccm::tgamma(x));
			add("lgamma", ccm::lgamma(x));
			add("lerp", ccm::lerp(x, y, z));
			add("ceil", ccm::ceil(x));
			add("floor", ccm::floor(x));
			add("nearbyint", ccm::nearbyint(x));
			add("rint", ccm::rint(x));
			add("round", ccm::round(x));
			add("trunc", ccm::trunc(x));
			add("cbrt", ccm::cbrt(x));
			add("hypot", ccm::hypot(x, y));
			add("hypot3", ccm::hypot(x, y, z));
			add("pow", ccm::pow(x, y));
			add("sqrt", ccm::sqrt(x));
			add("acos", ccm::acos(x));
			add("asin", ccm::asin(x));
			add("atan", ccm::atan(x));
			add("atan2", ccm::atan2(x, y));
			add("cos", ccm::cos(x));
			add("sin", ccm::sin(x));
			add("tan", ccm::tan(x));
			add("ext::approximately", ccm::ext::approximately(x, y, z));
			add("ext::clamp", ccm::ext::clamp(x));
			add("ext::cubic", ccm::ext::cubic(x, y, z, w, z));
			add("ext::degrees", ccm::ext::degrees(x));
			add("ext::delta_angle", ccm::ext::delta_angle(x, y));
			add("ext::fract", ccm::ext::fract(x));
			add("ext::inverse_lerp", ccm::ext::inverse_lerp(x, y, z));
			add("ext::lerp_angle", ccm::ext::lerp_angle(x, y, z));
			add("ext::lerp_smooth", ccm::ext::lerp_smooth(x, y, z, w));
			add("ext::move_towards", ccm::ext::move_towards(x, y, z));
			add("ext::move_towards_angle", ccm::ext::move_towards_angle(x, y, z));
			add("ext::normalize", ccm::ext::normalize(x, y, z));
			add("ext::ping_pong", ccm::ext::ping_pong(x, y));
			add("ext::radians", ccm::ext::radians(x));
			add("ext::rcp", ccm::ext::rcp(x));
			add("ext::remap", ccm::ext::remap(x, y, z, w, v));
			add("ext::repeat", ccm::ext::repeat(x, y));
			add("ext::saturate", ccm::ext::saturate(x));
			add("ext::sign", ccm::ext::sign(x));
			add("ext::smoothstep", ccm::ext::smoothstep(x, y, z));
			add("ext::step", ccm::ext::step(x, y));
			add("ext::unlerp", ccm::ext::unlerp(x, y, z));
			add("ext::unsafe::normalize", ccm::ext::unsafe::normalize(x, y, z));
			add("ext::unsafe::remap", ccm::ext::unsafe::remap(x, y, z, w, v));
			add("ext::unsafe::repeat", ccm::ext::unsafe::repeat(x, y));
			add("ext::unsafe::unlerp", ccm::ext::unsafe::unlerp(x, y, z));
		}

		for (unsigned j = 0; j < count; ++j)
		{
			std::printf("BITS %d %d %s %016llx\n", precision, mode, columns[j].name, static_cast<unsigned long long>(columns[j].checksum));
		}
	}
} // namespace

int main(int argc, char ** argv)
{
	const int modes[]  = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
	const char * trace = argc > 1 ? argv[1] : nullptr;

	for (int j = 0; j < 4; ++j)
	{
		if (std::fesetround(modes[j]) != 0)
		{
			return 1;
		}

#ifdef CCMATH_HAS_FENV_EXCEPTIONS
		volatile double negative = -0x1p-60;
		volatile double positive = 0x1.bp-60;
		volatile float single	 = 0x1.23p-60F;
		if ((modes[j] == FE_DOWNWARD && ccm::erf(negative) != -0x1.20dd750429b6ep-60) ||
			(modes[j] == FE_TOWARDZERO && ccm::erf(positive) != 0x1.e775b57706648p-60) || (modes[j] == FE_UPWARD && ccm::erf(single) != 0x1.485bbep-60F))
		{
			std::fprintf(stderr, "Unexpected tiny erf result in rounding mode %d\n", modes[j]);
			return 1;
		}
#endif

		run<float>(j, trace);
		run<double>(j, trace);
		if (std::fegetround() != modes[j])
		{
			return 1;
		}
	}
}
