#pragma once

#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/__internal/types/sign.hpp"

namespace ccm::test
{
	// Prevent constexpr evaluation of inputs when exercising runtime dispatch paths.
	template <typename T>
	inline T runtime_value(T value)
	{
		volatile T sink = value;
		return sink;
	}

	template <typename T>
	T runtime_signaling_nan()
	{
		using Bits = ccm::_internal::support::fp::FPBits<T>;
		return Bits::signaling_nan(ccm::_internal::types::Sign::POS, runtime_value(1U)).get_val();
	}
} // namespace ccm::test

// MSVC on Windows has no __int128, so multiword::mul2 uses a fallback path that
// MSVC cannot evaluate in constexpr contexts.
#if defined(_MSC_VER) && !defined(__clang__)
	#define CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL 0
#else
	#define CCMATH_TEST_CONSTEXPR_MULTIWORD_MUL 1
#endif
