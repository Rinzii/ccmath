#pragma once

#include <cmath>

namespace ccm::test::oracle::cross_libm
{
	enum class disagreement_kind
	{
		ulp_ordinary,
		exceptional_policy,
		nan_sign,
		signed_zero,
		exact_match,
	};

	template <typename T>
	inline disagreement_kind classify(T lhs, T rhs)
	{
		if (lhs == rhs)
		{
			return std::signbit(lhs) == std::signbit(rhs) ? disagreement_kind::exact_match : disagreement_kind::signed_zero;
		}

		if (std::isnan(lhs) && std::isnan(rhs))
		{
			return std::signbit(lhs) == std::signbit(rhs) ? disagreement_kind::exact_match : disagreement_kind::nan_sign;
		}

		return std::isfinite(lhs) && std::isfinite(rhs) ? disagreement_kind::ulp_ordinary : disagreement_kind::exceptional_policy;
	}

	inline const char * disagreement_name(disagreement_kind kind)
	{
		switch (kind)
		{
		case disagreement_kind::ulp_ordinary	  : return "ulp_ordinary";
		case disagreement_kind::exceptional_policy: return "exceptional_policy";
		case disagreement_kind::nan_sign		  : return "nan_sign";
		case disagreement_kind::signed_zero		  : return "signed_zero";
		case disagreement_kind::exact_match		  : return "exact_match";
		}
		return "unknown";
	}
} // namespace ccm::test::oracle::cross_libm
