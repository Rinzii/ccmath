#pragma once

#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>

namespace ccm::bench
{
	struct BatchDeleter
	{
		void operator()(void * ptr) const noexcept
		{
			::operator delete[](ptr, std::align_val_t{64});
		}
	};

	template <typename T>
	auto make_batch_buffer(std::size_t count)
	{
		static_assert(std::is_floating_point_v<T>);
		if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
		{
			throw std::bad_array_new_length{};
		}

		auto * ptr = static_cast<T *>(::operator new[](count * sizeof(T), std::align_val_t{64}));
		return std::unique_ptr<T[], BatchDeleter>{ptr};
	}

	template <typename Kernel, typename T, typename... Inputs>
	void measure_batch(benchmark::State & state, Kernel kernel, std::size_t count, T * out, const Inputs *... inputs)
	{
		kernel(inputs..., out, count);
		benchmark::ClobberMemory();

		for (auto _ : state)
		{
			kernel(inputs..., out, count);
			benchmark::ClobberMemory();
		}

		state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(count));
	}
} // namespace ccm::bench
