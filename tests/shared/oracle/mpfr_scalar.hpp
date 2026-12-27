#pragma once

#include <mpfr.h>

#include <cfenv>
#include <cmath>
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
			using Limits = std::numeric_limits<T>;
			if (mpfr_regular_p(value))
			{
				const auto exponent = mpfr_get_exp(value);
				if (exponent < Limits::min_exponent)
				{
					constexpr int shift = Limits::digits - Limits::min_exponent;
					mpfr_t units;
					mpfr_init2(units, mpfr_get_prec(value));
					mpfr_mul_2si(units, value, shift, MPFR_RNDN);
					mpfr_rint(units, units, rounding);
					const T rounded = mpfr_get_ld(units, MPFR_RNDN);
					mpfr_clear(units);
					return std::ldexp(rounded, -shift);
				}

				if (exponent > Limits::max_exponent)
				{
					const bool negative		 = mpfr_signbit(value) != 0;
					const bool toward_finite = rounding == MPFR_RNDZ || rounding == (negative ? MPFR_RNDU : MPFR_RNDD);
					const T overflow		 = toward_finite ? Limits::max() : Limits::infinity();
					return negative ? -overflow : overflow;
				}
			}

			return mpfr_get_ld(value, rounding);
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
