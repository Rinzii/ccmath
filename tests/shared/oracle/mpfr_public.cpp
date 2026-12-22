// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/ccmath.hpp>

#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <random>
#include <string_view>
#include <type_traits>
#include <vector>

namespace
{
	using namespace ccm::test::oracle;

	enum class Domain
	{
		positive,
		power,
		unit,
		exponential,
		logarithmic,
		angle,
		gamma,
		real
	};

	template <typename T>
	using Limits = std::numeric_limits<T>;

	template <typename T>
	void neighbors(std::vector<T> & inputs, T center)
	{
		inputs.push_back(center);
		inputs.push_back(std::nextafter(center, Limits<T>::infinity()));
		inputs.push_back(std::nextafter(center, -Limits<T>::infinity()));
	}

	// A root of log|Gamma(x)| can lie within one representable step of a pole.
	template <typename T>
	void gamma_cases(std::vector<T> & inputs)
	{
		mpfr_scratch<1> ref;
		ref.ensure(Limits<T>::digits + 32);
		const int end = Limits<T>::digits > 64 ? 35 : (Limits<T>::digits > 24 ? 22 : 12);
		for (int pole = 2; pole < end; ++pole)
		{
			for (int side : {0, 1})
			{
				T inside  = -T(pole) - T(0.5);
				T outside = -T(pole + side);
				neighbors(inputs, outside);
				for (;;)
				{
					const T mid = (inside + outside) / 2;
					if (mid == inside || mid == outside)
						break;
					mpfr_set_scalar(ref.in[0], mid);
					int sign{};
					mpfr_lgamma(ref.out, &sign, ref.in[0], MPFR_RNDN);
					if (mpfr_sgn(ref.out) < 0)
						inside = mid;
					else
						outside = mid;
				}
				neighbors(inputs, inside);
				neighbors(inputs, outside);
			}
		}

		if constexpr (Limits<T>::digits == 24)
		{
			neighbors(inputs, T(0x1.18522p5F));
			neighbors(inputs, T(0x1.895f1cp121F));
		}
		else if constexpr (Limits<T>::digits == 53)
		{
			neighbors(inputs, T(0x1.573fae561f648p7));
			neighbors(inputs, T(0x1.754d9278b51a8p1014));
		}
		else if constexpr (Limits<T>::digits == 64)
		{
			neighbors(inputs, T(0x6.db8c603359a9711p+8L));
			neighbors(inputs, std::ldexp(T(0x5.c6aa645fffef5fa8p+0L), 16368));
		}
		else if constexpr (Limits<T>::digits == 113)
		{
			neighbors(inputs, T(0x6.db8c603359a971081bc4a2e9dfd4p+8L));
			neighbors(inputs, std::ldexp(T(0x5.c6aa645fffef5fa912b9b480f7d8p+0L), 16368));
		}
		neighbors(inputs, Limits<T>::min() / 4);
		neighbors(inputs, -Limits<T>::min() / 4);
		const T limit = Limits<T>::max_exponent == 128 ? T(35) : (Limits<T>::max_exponent == 1024 ? T(171) : T(1755));
		for (int j = -3; j < 4; ++j)
		{
			neighbors(inputs, limit + T(j) + T(0.5));
			neighbors(inputs, -limit - T(j) - T(0.5));
		}
	}

	template <typename T>
	T scattered(std::mt19937_64 & rng)
	{
		constexpr int bottom = Limits<T>::min_exponent - Limits<T>::digits;
		constexpr int top	 = Limits<T>::max_exponent;
		const int exponent	 = bottom + static_cast<int>(rng() % static_cast<std::uint64_t>(top - bottom));
		const T significand	 = (T{1} + std::generate_canonical<T, Limits<T>::digits>(rng)) * T(0.5);
		return std::ldexp(significand, exponent + 1);
	}

	template <typename T>
	std::vector<T> samples(Domain domain, unsigned count)
	{
		using L = Limits<T>;
		std::vector<T> values{T{0}, T(-0.0), L::denorm_min(), -L::denorm_min(), L::max(), -L::max(), L::infinity(), -L::infinity(), L::quiet_NaN()};
		for (const T a : {L::min(), L::epsilon(), T(0.5), T{1}, T{2}, T{8}})
		{
			neighbors(values, a);
			neighbors(values, -a);
		}
		constexpr T ln2		= T(0.6931471805599453094172321214581765680755L);
		constexpr T half_pi = T(1.570796326794896619231321691639751442099L);
		if (domain == Domain::angle)
		{
			const auto both = [&values](T x)
			{
				neighbors(values, x);
				neighbors(values, -x);
			};
			for (int j = 1; j <= 32; ++j)
			{
				both(T(j) * half_pi);
				both(T(2 * j - 1) * (half_pi / 32));
				both(T(2 * j - 1) * (half_pi / 2));
			}
			for (int e : {17, 18, 19, 20, 21, 22, 23, 50, 100, L::max_exponent - 1})
				both(std::ldexp(T{1}, e));

			// Tightest centering bounds from tools/proofs/math/check_reduction.py.
			if constexpr (L::digits == 24)
			{
				both(T(0x1.f37c8ap90));
				both(T(0x1.f37c8ap94));
			}
			else if constexpr (L::digits == 53)
			{
				both(T(0x1.6ac5b262ca1ffp844));
				both(T(0x1.6ac5b262ca1ffp848));
			}
			else if constexpr (L::digits == 64)
				both(std::ldexp(T(0x1.e5156cca44a8ddc2p0L), 10593));
			else if constexpr (L::digits == 113)
				both(std::ldexp(T(0x1.b19ee7c329d7d951906d1e11b5cfp0L), 1963));
		}
		if (domain == Domain::exponential)
		{
			for (T x : {T(0.0625), T(0.25), T(0x1.375p-3), T(0x1.eedp-3), T(0x1.b2ap-4), T(0x1.2e4p0)})
			{
				neighbors(values, x);
				neighbors(values, -x);
			}
			for (int e : {L::max_exponent, L::max_exponent + 1, L::min_exponent - 1, L::min_exponent - L::digits, L::min_exponent - L::digits - 1})
			{
				neighbors(values, T(e) * ln2);
				neighbors(values, T(e));
			}
		}
		if (domain == Domain::gamma)
		{
			gamma_cases(values);
			constexpr int bins = L::digits <= 53 ? 32 : 8;
			for (int j = 0; j <= 4 * bins; ++j)
			{
				const T power  = std::ldexp(T{1}, j / bins - 1);
				const T center = T{1} + T(j % bins) / bins;
				neighbors(values, power * center);
				neighbors(values, power * (center + T(0.5) / bins));
			}
		}
		std::mt19937_64 rng{85473251};
		for (unsigned j = 0; j < count; ++j)
		{
			const T v			 = std::generate_canonical<T, L::digits>(rng);
			const T w			 = v + v - 1;
			const T large		 = scattered<T>(rng);
			const T signed_large = (rng() & 1U) ? -large : large;
			T x{};
			switch (domain)
			{
			case Domain::power		: x = j % 3 == 0 ? signed_large : (j % 3 == 1 ? 4 * v : 1 + (w * 8) * L::epsilon()); break;
			case Domain::positive	: x = j % 2 == 0 ? large : 8 * v; break;
			case Domain::unit		: x = j % 2 == 0 ? w : std::ldexp(w, -static_cast<int>(rng() % L::digits)); break;
			case Domain::exponential: x = j % 2 == 0 ? w * T(L::max_exponent) : w * 8; break;
			case Domain::logarithmic: x = j % 2 == 0 ? large : w; break;
			case Domain::angle		: x = j % 2 == 0 ? signed_large : T{4} * half_pi * w; break;
			case Domain::gamma		: x = j % 3 == 0 ? v * 8 : (j % 3 == 1 ? w * 64 : w * T(L::max_exponent) / 8); break;
			case Domain::real		: x = j % 2 == 0 ? signed_large : 10 * w; break;
			}
			values.push_back(x);
		}
		return values;
	}

	template <typename T>
	bool same(T a, T b)
	{
		if (std::isnan(a) || std::isnan(b))
			return std::isnan(a) && std::isnan(b);
		return a == b && std::signbit(a) == std::signbit(b);
	}

	template <typename T>
	unsigned distance(T actual, T expected)
	{
		if (same(actual, expected))
			return 0;

		if (std::isfinite(actual) && std::isfinite(expected) && std::signbit(actual) == std::signbit(expected))
		{
			for (unsigned i = 1; i <= 32; ++i)
			{
				expected = std::nextafter(expected, actual);
				if (same(expected, actual))
					return i;
			}
		}
		return std::numeric_limits<unsigned>::max();
	}

	int log_gamma(mpfr_ptr y, mpfr_srcptr x, mpfr_rnd_t mode)
	{
		int sign{};
		return mpfr_lgamma(y, &sign, x, mode);
	}

	using Unary	 = int (*)(mpfr_ptr, mpfr_srcptr, mpfr_rnd_t);
	using Binary = int (*)(mpfr_ptr, mpfr_srcptr, mpfr_srcptr, mpfr_rnd_t);

	template <typename T>
	struct Case
	{
		const char * name;
		Domain domain;
		unsigned limit;
		T (*apply)(T);
		Unary reference;
		T (*apply_binary)(T, T) = nullptr;
		Binary reference_binary = nullptr;
	};

	template <typename T, typename Input>
	T reference_value(const Case<Input> & op, mpfr_scratch<2> & ref, T x, T y, mpfr_rnd_t mode)
	{
		// For nearest rounding, both MPFR bounds must round to the same value in T. Twice the precision can still put sqrt(max) on a midpoint.
		const auto evaluate = [&](mpfr_rnd_t direction)
		{
			if (op.reference)
				return op.reference(ref.out, ref.in[0], direction);
			return op.reference_binary(ref.out, ref.in[0], ref.in[1], direction);
		};
		for (;;)
		{
			mpfr_set_scalar(ref.in[0], x);
			mpfr_set_scalar(ref.in[1], y);
			const int inexact = evaluate(mode);
			if (mode != MPFR_RNDN || inexact == 0)
				return mpfr_get_scalar<T>(ref.out, mode);
			evaluate(MPFR_RNDD);
			const T lo = mpfr_get_scalar<T>(ref.out, mode);
			evaluate(MPFR_RNDU);
			const T hi = mpfr_get_scalar<T>(ref.out, mode);
			if (same(lo, hi))
				return lo;
			if (ref.precision >= 65536)
			{
				std::fprintf(stderr, "Ambiguous MPFR interval for %s(%La,%La)\n", op.name, static_cast<long double>(x), static_cast<long double>(y));
				std::abort();
			}
			ref.ensure(2 * ref.precision);
		}
	}

	template <bool ViaDouble = false, typename T>
	bool check(const Case<T> & op, unsigned count)
	{
		using Target = std::conditional_t<ViaDouble, double, T>;
		if (std::fesetround(FE_TONEAREST) != 0)
			return false;
		const auto data = samples<T>(op.domain, count);
		std::vector<T> other(data.size(), T{1});
		if (op.apply_binary)
		{
			std::mt19937_64 rng{6144879};
			for (std::size_t j = 0; j < data.size(); ++j)
			{
				if (j % 4 == 0)
					other[j] = -scattered<T>(rng);
				else if (j % 4 == 1)
					other[j] = data[(j * 17) % data.size()];
				else if (j % 4 == 2)
					other[j] = T(-1.5);
				else
					other[j] = T{3};
			}
		}
		if (op.domain == Domain::power)
		{
			constexpr T fixed[]{T(3), T(4), T(10), T(-2), T(-3), T(1.5), T(-0.5), T(0.5), T(-1), T(0.25)};
			std::mt19937_64 rng{84175491};
			for (std::size_t j = 0; j < data.size(); ++j)
			{
				if (j % 4 == 0)
					other[j] = (2 * std::generate_canonical<T, Limits<T>::digits>(rng) - 1) * 24;
				else if (j % 4 != 1)
					other[j] = fixed[((j / 4) * 2 + (j % 2)) % 10];
			}
		}
		mpfr_scratch<2> ref;
		ref.ensure(3 * Limits<T>::digits + 32);
		bool passed = true;
		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
				return false;
			const auto rounding	 = fe_to_mpfr_rounding(mode);
			unsigned worst		 = 0;
			std::size_t failures = 0;
			for (std::size_t j = 0; j < data.size(); ++j)
			{
				const auto convert = [&](T v) -> Target
				{
					if constexpr (ViaDouble)
					{
						mpfr_set_scalar(ref.in[0], v);
						return mpfr_get_d(ref.in[0], rounding);
					}
					else
						return v;
				};
				const Target a		  = convert(data[j]);
				const Target b		  = convert(other[j]);
				const Target expected = reference_value(op, ref, a, b, rounding);
				volatile T x		  = data[j];
				volatile T y		  = other[j];
				const T actual		  = op.apply ? op.apply(x) : op.apply_binary(x, y);
				auto error			  = distance(static_cast<Target>(actual), expected);
				if constexpr (ViaDouble)
				{
					const double direct = op.apply ? ccm::expm1(a) : ccm::pow(a, b);
					if (!same(actual, static_cast<T>(direct)))
						error = std::numeric_limits<unsigned>::max();
				}
				if (error > worst)
					worst = error;
				if (error > op.limit)
				{
					if (failures < 3)
					{
						std::fprintf(stderr,
									 "%s p=%d mode=%d x=%La y=%La actual=%La expected=%La ulps=%u\n",
									 op.name,
									 Limits<T>::digits,
									 mode,
									 static_cast<long double>(x),
									 static_cast<long double>(y),
									 static_cast<long double>(actual),
									 static_cast<long double>(expected),
									 error);
					}
					++failures;
				}
			}
			std::printf("%s p=%d mode=%d count=%zu max_ulp=%u failures=%zu\n", op.name, Limits<T>::digits, mode, data.size(), worst, failures);
			passed = passed && failures == 0 && std::fegetround() == mode;
		}
		return std::fesetround(FE_TONEAREST) == 0 && passed;
	}

	// The sum lies on the denorm_min^2 grid below 4 * 2^(2*max_exponent). Only the final square root should round.
	template <typename T>
	bool check_hypot3(unsigned count)
	{
		using L = Limits<T>;

		struct Triple
		{
			T x, y, z;
		};

		if (std::fesetround(FE_TONEAREST) != 0)
			return false;
		constexpr T tiny = L::denorm_min();
		constexpr T high = L::max();
		std::vector<Triple> inputs;
		for (int e : {L::min_exponent - 1, -1, 0, 1, L::max_exponent - 1})
		{
			const T a = std::ldexp(T(1) + L::epsilon(), e);
			inputs.push_back({a, T(0), T(-0.0)});
			inputs.push_back({T(0), -a, T(0)});
			inputs.push_back({T(-0.0), T(0), a});
		}
		for (T x : {T(0), tiny, 2 * tiny, 3 * tiny, L::min() - tiny, L::min(), T(1), high / 2, high})
		{
			for (T y : {T(0), tiny, 4 * tiny, L::min(), T(1), high / 2, high})
			{
				for (T z : {T(0), tiny, 6 * tiny, L::min(), T(1), high / 2, high})
					inputs.push_back({-x, y, -z});
			}
		}
		std::mt19937_64 rng{2749071};
		for (unsigned j = 0; j < count; ++j)
		{
			const auto random = [&]()
			{
				return std::generate_canonical<T, L::digits>(rng);
			};
			const int e = j % 3 == 0 ? L::min_exponent - 1 : j % 3 == 1 ? L::max_exponent : 2;
			inputs.push_back({std::ldexp(random(), e), -std::ldexp(random(), e), std::ldexp(random(), e)});
			inputs.push_back({scattered<T>(rng), -scattered<T>(rng), scattered<T>(rng)});
		}

		mpfr_scratch<4> ref;
		ref.ensure(2 * L::digits);
		mpfr_set_prec(ref.out, 2 * (L::max_exponent - L::min_exponent + L::digits) + 2);
		mpfr_ptr squares[]{ref.in[0], ref.in[1], ref.in[2]};
		bool passed = true;
		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
				return false;
			const auto rounding	 = fe_to_mpfr_rounding(mode);
			unsigned worst		 = 0;
			std::size_t failures = 0;
			for (const auto & input : inputs)
			{
				mpfr_set_scalar(squares[0], input.x);
				mpfr_set_scalar(squares[1], input.y);
				mpfr_set_scalar(squares[2], input.z);
				for (auto square : squares)
					if (mpfr_sqr(square, square, MPFR_RNDN) != 0)
						return false;
				if (mpfr_sum(ref.out, squares, 3, MPFR_RNDN) != 0)
					return false;
				T expected = T(0);
				bool exact = true;
				if (mpfr_zero_p(ref.out) == 0)
				{
					// A subnormal loses one bit per exponent step. Reduce the precision before taking the root to avoid double rounding.
					const int e	   = static_cast<int>(mpfr_get_exp(ref.out));
					const int root = (e + (e > 0 ? 1 : 0)) / 2;
					const int lost = root < L::min_exponent ? L::min_exponent - root : 0;
					mpfr_set_prec(ref.in[3], L::digits - lost);
					mpfr_sqrt(ref.in[3], ref.out, rounding);
					expected		= mpfr_get_scalar<T>(ref.in[3], rounding);
					const bool axis = (input.x != 0) + (input.y != 0) + (input.z != 0) == 1;
					exact			= axis || lost != 0 || root >= L::max_exponent;
				}
				const T actual		 = ccm::hypot(input.x, input.y, input.z);
				const unsigned error = distance(actual, expected);
				if (error > worst)
					worst = error;
				if (error > (exact ? 0U : 4U) && ++failures <= 6)
					std::fprintf(stderr,
								 "hypot3 p=%d mode=%d (%La,%La,%La) actual=%La expected=%La ulp=%u\n",
								 L::digits,
								 mode,
								 static_cast<long double>(input.x),
								 static_cast<long double>(input.y),
								 static_cast<long double>(input.z),
								 static_cast<long double>(actual),
								 static_cast<long double>(expected),
								 error);
			}
			std::printf("hypot3 p=%d mode=%d count=%zu max_ulp=%u failures=%zu\n", L::digits, mode, inputs.size(), worst, failures);
			passed = passed && failures == 0 && std::fegetround() == mode;
		}
		return std::fesetround(FE_TONEAREST) == 0 && passed;
	}

	template <typename T>
	bool check_scale(unsigned count)
	{
		using L = Limits<T>;
		if (std::fesetround(FE_TONEAREST) != 0)
			return false;
		const auto data = samples<T>(Domain::real, count);
		mpfr_scratch<1> ref;
		ref.ensure(L::digits);
		bool passed			= true;
		constexpr int bound = 3 * L::max_exponent;
		for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
		{
			if (std::fesetround(mode) != 0)
				return false;
			const auto rounding	 = fe_to_mpfr_rounding(mode);
			std::size_t failures = 0;
			std::size_t total	 = 0;
			for (T value : data)
			{
				mpfr_set_scalar(ref.in[0], value);
				const int e		 = value != 0 && std::isfinite(value) ? static_cast<int>(mpfr_get_exp(ref.in[0])) : 0;
				const int normal = L::min_exponent - e;
				const int high	 = L::max_exponent - e;
				const int low	 = normal - L::digits;
				for (int exp : {-bound, low - 1, low, low + 1, normal - 1, normal, -1, 0, 1, high, high + 1, bound})
				{
					mpfr_mul_2si(ref.out, ref.in[0], exp, MPFR_RNDN);
					const T expected = mpfr_get_scalar<T>(ref.out, rounding);
					volatile T x	 = value;
					// Even the smallest magnitude overflows at +bound and the largest underflows at -bound.
					volatile int k	= exp == bound ? Limits<int>::max() : exp == -bound ? Limits<int>::min() : exp;
					volatile long l = exp == bound ? Limits<long>::max() : exp == -bound ? Limits<long>::min() : exp;
					const T results[]{ccm::ldexp(x, k), ccm::scalbn(x, k), ccm::scalbn(x, l), ccm::scalbln(x, l)};
					for (T actual : results)
					{
						++total;
						if (!same(expected, actual))
						{
							if (failures < 3)
								std::fprintf(stderr,
											 "scale p=%d mode=%d x=%La exponent=%ld got=%La expected=%La\n",
											 L::digits,
											 mode,
											 static_cast<long double>(value),
											 l,
											 static_cast<long double>(actual),
											 static_cast<long double>(expected));
							++failures;
						}
					}
				}
			}
			std::printf("scale p=%d mode=%d count=%zu mismatches=%zu\n", L::digits, mode, total, failures);
			passed = passed && failures == 0 && std::fegetround() == mode;
		}
		return std::fesetround(FE_TONEAREST) == 0 && passed;
	}

	// The midpoint of each 1/32 octave interval is a tgamma selection boundary.
	bool gamma_bins(unsigned per_bin)
	{
		std::mt19937_64 rng{9212966};
		mpfr_scratch<1> ref;
		// Reference values are normal or zero here, so 53 bits suffice for exact conversion.
		ref.ensure(53);
		bool passed = true;
		for (bool log : {false, true})
		{
			for (int mode : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO})
			{
				if (std::fesetround(mode) != 0)
					return false;
				const auto rounding = fe_to_mpfr_rounding(mode);
				unsigned worst		= 0;
				double arg			= 0;
				for (std::uint64_t k = 0; k < 128; ++k)
				{
					const auto base = 0x3fe0000000000000ULL + (k << 47U);
					for (unsigned j = 0; j < per_bin; ++j)
					{
						const auto half = 1ULL << (j % 3U == 0 ? 46U : (j % 3U == 1 ? 18U : 42U));
						const auto key	= base + (1ULL << 46U) - half + (rng() & (2 * half - 1));
						double input{};
						std::memcpy(&input, &key, sizeof(input));
						mpfr_set_d(ref.in[0], input, MPFR_RNDN);
						if (log)
							log_gamma(ref.out, ref.in[0], rounding);
						else
							mpfr_gamma(ref.out, ref.in[0], rounding);
						volatile double x	 = input;
						const double actual	 = log ? ccm::lgamma(x) : ccm::tgamma(x);
						const unsigned error = distance(actual, mpfr_get_d(ref.out, rounding));
						if (error > worst)
						{
							worst = error;
							arg	  = input;
						}
					}
				}
				std::printf("%s p=53 mode=%d count=%llu max_ulp=%u at=%a\n", log ? "lgamma" : "tgamma", mode, 128ULL * per_bin, worst, arg);
				passed = passed && worst <= 1 && std::fegetround() == mode;
			}
		}
		return passed;
	}

	template <typename T>
	bool run(unsigned count, std::string_view function)
	{
		const Case<T> ops[]{{"sin", Domain::angle, 2, ccm::sin<T>, mpfr_sin},
							{"cos", Domain::angle, 2, ccm::cos<T>, mpfr_cos},
							{"tan", Domain::angle, 1, ccm::tan<T>, mpfr_tan},
							{"asin", Domain::unit, 2, ccm::asin<T>, mpfr_asin},
							{"acos", Domain::unit, 2, ccm::acos<T>, mpfr_acos},
							{"atan", Domain::real, 4, ccm::atan<T>, mpfr_atan},
							{"atan2", Domain::real, 4, nullptr, nullptr, ccm::atan2<T>, mpfr_atan2},
							{"exp", Domain::exponential, 2, ccm::exp<T>, mpfr_exp},
							{"exp2", Domain::exponential, 2, ccm::exp2<T>, mpfr_exp2},
							{"expm1", Domain::exponential, 4, ccm::expm1<T>, mpfr_expm1},
							{"log", Domain::positive, 2, ccm::log<T>, mpfr_log},
							{"log2", Domain::positive, 2, ccm::log2<T>, mpfr_log2},
							{"log10", Domain::positive, 4, ccm::log10<T>, mpfr_log10},
							{"log1p", Domain::logarithmic, 4, ccm::log1p<T>, mpfr_log1p},
							{"sinh", Domain::exponential, 4, ccm::sinh<T>, mpfr_sinh},
							{"cosh", Domain::exponential, 4, ccm::cosh<T>, mpfr_cosh},
							{"tanh", Domain::real, 4, ccm::tanh<T>, mpfr_tanh},
							{"asinh", Domain::real, 4, ccm::asinh<T>, mpfr_asinh},
							{"acosh", Domain::positive, 4, ccm::acosh<T>, mpfr_acosh},
							{"atanh", Domain::unit, 4, ccm::atanh<T>, mpfr_atanh},
							{"pow", Domain::power, Limits<T>::digits > 53 ? 4U : 0U, nullptr, nullptr, ccm::pow<T>, mpfr_pow},
							{"sqrt", Domain::positive, 0, ccm::sqrt<T>, mpfr_sqrt},
							{"cbrt", Domain::real, 2, ccm::cbrt<T>, mpfr_cbrt},
							{"hypot", Domain::real, 4, nullptr, nullptr, ccm::hypot<T>, mpfr_hypot},
							{"tgamma", Domain::gamma, 4, ccm::tgamma<T>, mpfr_gamma},
							{"lgamma", Domain::gamma, 4, ccm::lgamma<T>, log_gamma}};
		bool matched = function.empty() || function == "scale";
		bool passed	 = !matched || check_scale<T>(count);
		if (function.empty() || function == "hypot3")
		{
			matched = true;
			if (!check_hypot3<T>(count))
				passed = false;
		}
		for (const auto & op : ops)
		{
			if (function.empty() || function == op.name)
			{
				matched = true;
#if defined(CCM_CONFIG_DETERMINISTIC)
				if constexpr (Limits<T>::digits > 53)
				{
					if (op.domain == Domain::power || op.reference == mpfr_expm1)
					{
						// In deterministic mode, pow and expm1 use double at runtime even for wider inputs.
						auto projected = op;
						auto wide	   = op;
						if (op.domain == Domain::power)
						{
							projected.name	  = "pow-via64";
							projected.limit	  = 0;
							wide.name		  = "pow-wide";
							wide.apply_binary = ccm::_internal::gen::pow_gen<T>;
						}
						else
						{
							projected.name = "expm1-via64";
							wide.name	   = "expm1-wide";
							using namespace ccm::_internal::impl::extended;
							wide.apply = exponential<Exponential::minus_one, T>;
						}
						if (!check<true>(projected, count))
							passed = false;
						if (!check(wide, count))
							passed = false;
						continue;
					}
				}
#endif
				if (!check(op, count))
					passed = false;
			}
		}
		return matched && passed;
	}
} // namespace

int main(int argc, char ** argv)
{
	const int original				= std::fegetround();
	const unsigned count			= argc > 1 ? static_cast<unsigned>(std::strtoul(argv[1], nullptr, 10)) : 256U;
	const std::string_view function = argc > 2 ? argv[2] : "";
	if (function == "gamma-bins")
	{
		const bool ok = count > 0 && gamma_bins(count);
		return std::fesetround(original) == 0 && ok ? 0 : 1;
	}
	const bool a = run<float>(count, function);
	const bool b = run<double>(count, function);
	const bool c = run<long double>(count, function);
	return std::fesetround(original) == 0 && a && b && c ? 0 : 1;
}
