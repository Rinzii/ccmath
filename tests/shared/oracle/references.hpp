#pragma once

#include "majority.hpp"
#include "mpfr_scalar.hpp"
#include "softfloat_reference.hpp"

#include <string_view>

namespace ccm::test::oracle
{
	template <typename T>
	struct Reference
	{
		T value;
		std::string_view source;
	};

	template <typename T>
	Reference<T> independent_reference(std::string_view name, T x, T y = {}, T z = {}, int rounding = FE_TONEAREST, int exponent = 0);

	template <typename T>
	T mpfr_reference(std::string_view name, T x, T y = {}, T z = {}, int rounding = FE_TONEAREST, int exponent = 0, mpfr_prec_t precision = 256);

	template <typename T>
	Majority<T> compare_references(std::string_view name, T actual, T mpfr, Reference<T> independent, T x, T y = {}, T z = {}, int rounding = FE_TONEAREST);
} // namespace ccm::test::oracle
