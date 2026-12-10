#pragma once

#include "kernels.hpp"

namespace ccm::bench::power
{
	template <typename T>
	struct BatchFunctions
	{
		Batch<T> runtime;
		Batch<T> cube;
		Batch<T> seventh;
	};

	struct KernelFunctions
	{
		BatchFunctions<float> f32;
		BatchFunctions<double> f64;
	};
} // namespace ccm::bench::power
