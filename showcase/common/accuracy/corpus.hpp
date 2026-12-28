#pragma once

#include <array>

namespace ccm::showcase::accuracy
{
	inline constexpr std::array<double, 19> sqrt_corpus{
		0.0, 0.01, 0.1, 0.25, 0.5, 1.0, 2.0, 3.0, 4.0, 8.0, 16.0, 64.0, 128.0, 256.0, 1024.0, 1e-200, 1e200, 0x1.fffffffffffffp-1022, 0x1.0p512};
	inline constexpr std::array<double, 25> sin_corpus{0.0,
													   -0.0,
													   0.001,
													   -0.001,
													   0.1,
													   -0.1,
													   0.25,
													   -0.25,
													   0.5,
													   -0.5,
													   1.0,
													   -1.0,
													   1.5,
													   -1.5,
													   2.0,
													   -2.0,
													   3.141592653589793 / 6.0,
													   3.141592653589793 / 4.0,
													   3.141592653589793 / 3.0,
													   10.0,
													   -10.0,
													   100.0,
													   -100.0,
													   1e-8,
													   1e8};
} // namespace ccm::showcase::accuracy
