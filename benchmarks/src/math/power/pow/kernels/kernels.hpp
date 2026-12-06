#pragma once

#include <cstddef>
#include <vector>

namespace ccm::bench::power
{
	template <typename T>
	using Batch = void (*)(const T *, const T *, T *, std::size_t);

	template <typename T>
	struct Kernel
	{
		const char * name;
		const char * category;
		Batch<T> runtime;
		Batch<T> cube;
		Batch<T> seventh;
		const char * unavailable;
	};

	template <typename T>
	std::vector<Kernel<T>> kernels();
} // namespace ccm::bench::power
