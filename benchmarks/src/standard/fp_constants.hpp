#pragma once

#ifdef CCM_CONFIG_DETERMINISTIC
	#include <ccmath/math/compare/fpclassify.hpp>
	#include <ccmath/math/fmanip/ilogb.hpp>
#endif

#include <array>
#include <climits>
#include <cmath>
#include <ostream>

namespace ccm::bench::standard
{
	inline void write_fp_constants(std::ostream & stream)
	{
		constexpr std::array names{"FP_ILOGB0", "FP_ILOGBNAN", "INT_MAX", "FP_NAN", "FP_INFINITE", "FP_ZERO", "FP_SUBNORMAL", "FP_NORMAL"};
#ifdef CCM_CONFIG_DETERMINISTIC
		constexpr std::array codes{
			ccm::ilogb_zero, ccm::ilogb_nan, ccm::ilogb_infinite, ccm::fp_nan, ccm::fp_infinite, ccm::fp_zero, ccm::fp_subnormal, ccm::fp_normal};
#else
		constexpr std::array<int, 8> codes{FP_ILOGB0, FP_ILOGBNAN, INT_MAX, FP_NAN, FP_INFINITE, FP_ZERO, FP_SUBNORMAL, FP_NORMAL};
#endif
		static_assert(names.size() == codes.size());

		stream << ",\"fp_constants\":{";

		for (std::size_t i = 0; i < names.size(); ++i)
		{
			stream << (i == 0 ? "" : ",") << '"' << names[i] << "\":" << codes[i];
		}

		stream << '}';
	}
} // namespace ccm::bench::standard
