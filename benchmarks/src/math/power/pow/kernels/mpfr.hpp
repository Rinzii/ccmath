#pragma once

#include "../corpus.hpp"

namespace ccm::bench::power::mpfr_batch
{
	template <typename T>
	void evaluate(const Corpus<T> & corpus, benchmark::State * state);
}
