#pragma once

#include <mpfr.h>

#include <cfenv>
#include <cstddef>
#include <limits>
#include <type_traits>

namespace ccm::test::oracle
{
	inline mpfr_rnd_t fe_to_mpfr_rounding(int fe_mode)
	{
		switch (fe_mode)
		{
		case FE_UPWARD	  : return MPFR_RNDU;
		case FE_DOWNWARD  : return MPFR_RNDD;
		case FE_TOWARDZERO: return MPFR_RNDZ;
		case FE_TONEAREST :
		default			  : return MPFR_RNDN;
		}
	}

	template <typename T>
	inline void mpfr_set_scalar(mpfr_t value, T input)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			mpfr_set_flt(value, input, MPFR_RNDN);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			mpfr_set_d(value, input, MPFR_RNDN);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			mpfr_set_ld(value, input, MPFR_RNDN);
		}
	}

	// On AArch64, mpfr_get_ld can round the magnitude before restoring the sign. Convert only an exactly representable value.
	inline long double mpfr_get_bounded_ld(mpfr_srcptr value, mpfr_rnd_t rounding)
	{
		using L = std::numeric_limits<long double>;
		if (!mpfr_number_p(value) || mpfr_zero_p(value))
		{
			return mpfr_get_ld(value, rounding);
		}
		const bool negative	  = mpfr_signbit(value) != 0;
		const bool outward	  = rounding == MPFR_RNDA || (negative ? rounding == MPFR_RNDD : rounding == MPFR_RNDU);
		const auto e		  = mpfr_get_exp(value);
		constexpr int minimum = L::min_exponent - L::digits;
		if (e <= minimum)
		{
			bool up = outward;
			if (rounding == MPFR_RNDN && e == minimum)
			{
				mpfr_t midpoint;
				mpfr_init2(midpoint, 2);
				mpfr_set_ui_2exp(midpoint, 1, minimum - 1, MPFR_RNDN);
				up = mpfr_cmpabs(value, midpoint) > 0;
				mpfr_clear(midpoint);
			}
			const long double result = up ? L::denorm_min() : 0.0L;
			return negative ? -result : result;
		}
		mpfr_t rounded;
		mpfr_init2(rounded, e < L::min_exponent ? e - minimum : L::digits);
		mpfr_set(rounded, value, rounding);
		if (mpfr_inf_p(rounded) || mpfr_get_exp(rounded) > L::max_exponent)
		{
			mpfr_clear(rounded);
			const long double result = (outward || rounding == MPFR_RNDN) ? L::infinity() : L::max();
			return negative ? -result : result;
		}
		const long double result = mpfr_get_ld(rounded, MPFR_RNDN);
		mpfr_clear(rounded);
		return result;
	}

	template <typename T>
	inline T mpfr_get_scalar(const mpfr_t value, mpfr_rnd_t rounding)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return mpfr_get_flt(value, rounding);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return mpfr_get_d(value, rounding);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			if constexpr (std::numeric_limits<long double>::digits == 113)
			{
				return mpfr_get_bounded_ld(value, rounding);
			}
			else
			{
				return mpfr_get_ld(value, rounding);
			}
		}
	}

	// Per-thread MPFR scratch with N operands plus an output, reused across evaluations so the
	// exhaustive sweep does not allocate on every one of billions of references. Precision is fixed
	// for a campaign, so the grow case only runs on the first call.
	template <std::size_t N>
	struct mpfr_scratch
	{
		mpfr_t in[N];
		mpfr_t out;
		mpfr_prec_t precision = 0;

		mpfr_scratch()								   = default;
		mpfr_scratch(const mpfr_scratch &)			   = delete;
		mpfr_scratch & operator=(const mpfr_scratch &) = delete;

		~mpfr_scratch()
		{
			if (precision != 0)
			{
				for (std::size_t i = 0; i < N; ++i)
				{
					mpfr_clear(in[i]);
				}
				mpfr_clear(out);
			}
		}

		void ensure(mpfr_prec_t wanted)
		{
			if (precision >= wanted)
			{
				return;
			}
			if (precision != 0)
			{
				for (std::size_t i = 0; i < N; ++i)
				{
					mpfr_clear(in[i]);
				}
				mpfr_clear(out);
			}
			for (std::size_t i = 0; i < N; ++i)
			{
				mpfr_init2(in[i], wanted);
			}
			mpfr_init2(out, wanted);
			precision = wanted;
		}
	};

	template <std::size_t N>
	inline mpfr_scratch<N> & thread_scratch()
	{
		thread_local mpfr_scratch<N> scratch;
		return scratch;
	}
} // namespace ccm::test::oracle
