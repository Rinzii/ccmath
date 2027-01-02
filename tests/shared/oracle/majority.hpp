#pragma once

#include <cmath>
#include <optional>

namespace ccm::test::oracle
{
	enum class Agreement
	{
		unanimous,
		references,
		with_mpfr,
		with_independent,
		unresolved
	};

	template <typename T>
	struct Majority
	{
		std::optional<T> expected;
		Agreement agreement;
	};

	template <typename T>
	bool same_value(T a, T b)
	{
		if (std::isnan(a) || std::isnan(b))
		{
			return std::isnan(a) && std::isnan(b);
		}

		return a == b && (a != 0 || std::signbit(a) == std::signbit(b));
	}

	template <typename T>
	Majority<T> majority(T actual, T mpfr, T independent)
	{
		if (same_value(mpfr, independent))
		{
			return {mpfr, same_value(actual, mpfr) ? Agreement::unanimous : Agreement::references};
		}

		if (same_value(actual, mpfr))
		{
			return {mpfr, Agreement::with_mpfr};
		}

		if (same_value(actual, independent))
		{
			return {independent, Agreement::with_independent};
		}

		return {std::nullopt, Agreement::unresolved};
	}
} // namespace ccm::test::oracle
