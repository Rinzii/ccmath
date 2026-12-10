#pragma once

#include <cmath>
#include <cstdint>
#include <type_traits>

#ifndef MPFR_USE_INTMAX_T
	#define MPFR_USE_INTMAX_T
#endif
#include <mpfr.h>

namespace ccm::bench
{
	class MpfrValue
	{
	public:
		explicit MpfrValue(mpfr_prec_t precision)
		{
			mpfr_init2(value, precision);
		}

		~MpfrValue()
		{
			mpfr_clear(value);
		}

		MpfrValue(const MpfrValue &)			 = delete;
		MpfrValue & operator=(const MpfrValue &) = delete;

		MpfrValue(MpfrValue && other) noexcept : MpfrValue(MPFR_PREC_MIN)
		{
			mpfr_swap(value, other.value);
		}

		MpfrValue & operator=(MpfrValue && other) noexcept
		{
			mpfr_swap(value, other.value);
			return *this;
		}

		mpfr_ptr get() noexcept
		{
			return value;
		}

		mpfr_srcptr get() const noexcept
		{
			return value;
		}

	private:
		mpfr_t value;
	};

	class MpfrRange
	{
	public:
		MpfrRange(mpfr_exp_t minimum, mpfr_exp_t maximum)
			: previous_minimum(mpfr_get_emin()),
			  previous_maximum(mpfr_get_emax()),
			  previous_flags(mpfr_flags_save())
		{
			mpfr_set_emin(minimum);
			mpfr_set_emax(maximum);
		}

		~MpfrRange()
		{
			mpfr_set_emin(previous_minimum);
			mpfr_set_emax(previous_maximum);
			mpfr_flags_restore(previous_flags, MPFR_FLAGS_ALL);
		}

		MpfrRange(const MpfrRange &)			 = delete;
		MpfrRange & operator=(const MpfrRange &) = delete;

	private:
		mpfr_exp_t previous_minimum, previous_maximum;
		mpfr_flags_t previous_flags;
	};

	template <typename T>
	void set_mpfr(mpfr_ptr out, T input)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			mpfr_set_flt(out, input, MPFR_RNDN);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			mpfr_set_d(out, input, MPFR_RNDN);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			mpfr_set_ld(out, input, MPFR_RNDN);
		}
		else if constexpr (std::is_signed_v<T>)
		{
			mpfr_set_sj(out, static_cast<std::intmax_t>(input), MPFR_RNDN);
		}
		else
		{
			mpfr_set_uj(out, static_cast<std::uintmax_t>(input), MPFR_RNDN);
		}
		if constexpr (std::is_floating_point_v<T>)
		{
			if (mpfr_nan_p(out))
			{
				mpfr_setsign(out, out, std::signbit(input), MPFR_RNDN);
			}
		}
	}

	template <typename T>
	T get_mpfr(mpfr_srcptr input)
	{
		if constexpr (std::is_same_v<T, float>)
		{
			return mpfr_get_flt(input, MPFR_RNDN);
		}
		else if constexpr (std::is_same_v<T, double>)
		{
			return mpfr_get_d(input, MPFR_RNDN);
		}
		else if constexpr (std::is_same_v<T, long double>)
		{
			return mpfr_get_ld(input, MPFR_RNDN);
		}
		else if constexpr (std::is_signed_v<T>)
		{
			return static_cast<T>(mpfr_get_sj(input, MPFR_RNDN));
		}
		else
		{
			return static_cast<T>(mpfr_get_uj(input, MPFR_RNDN));
		}
	}
} // namespace ccm::bench
