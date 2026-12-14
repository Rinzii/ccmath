#pragma once

#include <string_view>

namespace ccm::test::oracle
{
	template <typename T>
	T softfloat_evaluate(std::string_view operation, T x, T y, T z, int rounding);

	float softfloat_convert(double x, int rounding);
	double softfloat_convert(float x, int rounding);
} // namespace ccm::test::oracle
