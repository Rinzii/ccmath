// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include <ccmath/__internal/config/arch/cpu_features.hpp>
#if defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION) && defined(CCM_TARGET_ARCH_X86) && defined(CCMATH_HAS_SCALAR_SSE2) && !defined(CCMATH_RUNTIME_X86)
	#error "An SSE2 target with CPU detection must use the shared feature cache"
#endif
#ifdef CCMATH_RUNTIME_X86
	#include <atomic>
	#include <cstdio>
	#include <thread>

using ccm::_internal::cpu_features;
using ccm::_internal::CpuFeatures;
using ccm::_internal::cpu_detail::decode;
const CpuFeatures & from_second_unit() noexcept;

constexpr unsigned flags = (1U << 19) | (1U << 12) | (1U << 27) | (1U << 28);
constexpr unsigned avx2	 = 1U << 5;
static_assert(!decode(flags, 0, avx2, 2).avx2);
static_assert(!decode(flags, 0, avx2, 4).fma);
static_assert(!decode(flags & ~(1U << 27), 0, avx2, 6).avx);
static_assert(!decode(flags & ~(1U << 28), 0, avx2, 6).avx2);
static_assert(!decode(flags, 0, 0, 6).avx2);
static_assert(decode(flags, 0, 0, 6).fma);
static_assert(decode(flags & ~(1U << 12), 0, avx2, 6).avx2);
static_assert(!decode(flags & ~(1U << 12), 0, avx2, 6).fma);

int main(int argc, char ** argv)
{
	constexpr unsigned count = 16;
	std::atomic<unsigned> ready{0};
	std::atomic<bool> start{false};
	std::thread workers[count];
	const CpuFeatures * seen[count]{};
	for (unsigned i = 0; i < count; i++)
	{
		workers[i] = std::thread(
			[&, i]
			{
				ready.fetch_add(1);
				while (!start.load())
					std::this_thread::yield();
				const auto * p = (i & 1) ? &from_second_unit() : &cpu_features();
				for (unsigned j = 0; j < 2048; j++)
				{
					if (!p->sse2 || (p->avx2 && !p->avx) || (p->fma && !p->avx) || p != &cpu_features() || p != &from_second_unit())
						return;
				}
				seen[i] = p;
			});
	}
	while (ready.load() != count)
		std::this_thread::yield();
	start.store(true);
	for (auto & worker : workers)
		worker.join();
	const auto & features = cpu_features();
	for (auto p : seen)
		if (p != &features)
			return 1;
	std::printf("Shared cache across %u threads and 2 translation units. SSE2=%d SSE4.1=%d AVX=%d AVX2=%d FMA=%d\n",
				count,
				features.sse2,
				features.sse41,
				features.avx,
				features.avx2,
				features.fma);

	if (argc == 2)
	{
		unsigned i = 0;
		const bool actual[]{features.sse2, features.sse41, features.avx, features.avx2, features.fma};
		for (bool capability : actual)
			if (argv[1][i++] != (capability ? '1' : '0'))
				return 2;
		if (argv[1][i] != '\0')
			return 2;
	}
	return 0;
}
#else
int main()
{
	return 0;
}
#endif
