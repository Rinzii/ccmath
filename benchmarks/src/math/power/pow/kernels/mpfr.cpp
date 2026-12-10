#include "mpfr.hpp"

#include "shared/mpfr.hpp"

#include <limits>
#include <vector>

namespace ccm::bench::power::mpfr_batch
{
	struct Operands;
}

namespace mpfr_batch = ccm::bench::power::mpfr_batch;

struct mpfr_batch::Operands
{
	std::vector<MpfrValue> bases;
	std::vector<MpfrValue> exponents;
	mpfr_ptr scratch;

	template <typename T, unsigned Power>
	static void batch(const Operands * operands, T * output, std::size_t count)
	{
		for (std::size_t i = 0; i < count; ++i)
		{
			const auto base	   = operands->bases[i].get();
			const auto scratch = operands->scratch;
			int ternary;
			if constexpr (Power == 0)
			{
				ternary = mpfr_pow(scratch, base, operands->exponents[i].get(), MPFR_RNDN);
			}
			else
			{
				ternary = mpfr_pow_ui(scratch, base, Power, MPFR_RNDN);
			}
			mpfr_subnormalize(scratch, ternary, MPFR_RNDN);
			output[i] = get_mpfr<T>(scratch);
		}
	}
};

template <typename T>
void mpfr_batch::evaluate(const Corpus<T> & corpus, benchmark::State * state)
{
	using Limits = std::numeric_limits<T>;

	const auto kernel = corpus.select(Operands::batch<T, 0>, Operands::batch<T, 3>, Operands::batch<T, 7>);

	const auto prepare = [&](const T * axis)
	{
		std::vector<MpfrValue> values;
		values.reserve(corpus.count);
		for (std::size_t i = 0; i < corpus.count; ++i)
		{
			set_mpfr(values.emplace_back(Limits::digits).get(), axis[i]);
		}
		return values;
	};

	MpfrValue scratch{Limits::digits};
	Operands operands{prepare(corpus.x.get()), {}, scratch.get()};
	if (kernel == Operands::batch<T, 0>)
	{
		operands.exponents = prepare(corpus.y.get());
	}
	MpfrRange range{Limits::min_exponent - Limits::digits + 1, Limits::max_exponent};
	if (state)
	{
		measure_batch(*state, kernel, corpus.count, corpus.out.get(), &operands);
	}
	else
	{
		kernel(&operands, corpus.out.get(), corpus.count);
	}
}

template void mpfr_batch::evaluate(const ccm::bench::power::Corpus<float> &, benchmark::State *);
template void mpfr_batch::evaluate(const ccm::bench::power::Corpus<double> &, benchmark::State *);
