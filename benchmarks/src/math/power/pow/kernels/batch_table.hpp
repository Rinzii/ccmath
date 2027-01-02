#pragma once

namespace ccm::bench::power::CCM_POW_NAMESPACE
{
	template <typename T>
	constexpr BatchFunctions<T> functions()
	{
		BatchFunctions<T> selected{};
#ifdef CCM_POW_RUNTIME
		selected.runtime = batch<T, 0>;
#endif

#ifdef CCM_POW_FIXED
		selected.cube	 = batch<T, 3>;
		selected.seventh = batch<T, 7>;
#endif

		return selected;
	}

	extern const KernelFunctions table{functions<float>(), functions<double>()};
} // namespace ccm::bench::power::CCM_POW_NAMESPACE
