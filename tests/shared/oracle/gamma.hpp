#pragma once

namespace ccm::test::oracle
{
	enum class GammaFunction
	{
		gamma,
		log_abs_gamma
	};

	template <typename T>
	T johansson_gamma(T x, GammaFunction function, int rounding);
} // namespace ccm::test::oracle
