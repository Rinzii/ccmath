// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include <ccmath/__internal/config/arch/cpu_features.hpp>

#if defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION) && defined(CCM_TARGET_ARCH_X86) && defined(CCMATH_HAS_SCALAR_SSE2) && !defined(CCMATH_RUNTIME_X86)
	#error "An SSE2 target with CPU detection must use the shared feature cache"
#endif

#if defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION) && defined(CCMATH_HAS_SCALAR_NEON64) && !defined(CCMATH_RUNTIME_ARM64)
	#error "An ARM64 target with CPU detection must use the shared feature cache"
#endif

#if defined(CCMATH_RUNTIME_X86) || defined(CCMATH_RUNTIME_ARM64)
	#include <atomic>
	#include <iostream>
	#include <thread>

using ccm::_internal::cpu_features;
using ccm::_internal::CpuFeatures;
const CpuFeatures & from_second_unit() noexcept;

	#ifdef CCMATH_RUNTIME_X86
using ccm::_internal::cpu_detail::decode;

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
	#endif

static_assert(!ccm::_internal::rt::use_native_math());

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
				{
					std::this_thread::yield();
				}

				const auto * p = (i & 1) ? &from_second_unit() : &cpu_features();

				for (unsigned j = 0; j < 2048; j++)
				{
					if (p != &cpu_features() || p != &from_second_unit())
					{
						return;
					}
				}

				seen[i] = p;
			});
	}

	while (ready.load() != count)
	{
		std::this_thread::yield();
	}

	start.store(true);

	for (auto & worker : workers)
	{
		worker.join();
	}

	const auto & features = cpu_features();

	for (auto p : seen)
	{
		if (p != &features)
		{
			return 1;
		}
	}

	std::cout << "Shared cache across " << count << " threads and 2 translation units. ";
	#ifdef CCMATH_RUNTIME_X86
	if (!features.sse2 || (features.avx2 && !features.avx) || (features.fma && !features.avx))
	{
		return 1;
	}

	const bool actual[]{features.sse2, features.sse41, features.avx, features.avx2, features.fma};
	std::cout << "SSE2=" << features.sse2 << " SSE4.1=" << features.sse41 << " AVX=" << features.avx << " AVX2=" << features.avx2 << " FMA=" << features.fma
			  << '\n';
	#else
		#if defined(__linux__) && defined(HWCAP_ASIMD)
	if (features.neon != ((getauxval(AT_HWCAP) & HWCAP_ASIMD) != 0))
	{
		return 1;
	}
		#endif

	if (features.neon != ccm::_internal::rt::use_native_math())
	{
		return 1;
	}

	const bool actual[]{features.neon};
	std::cout << "NEON=" << features.neon << '\n';
	#endif

	if (argc == 2)
	{
		unsigned i = 0;

		for (bool capability : actual)
		{
			if (argv[1][i++] != (capability ? '1' : '0'))
			{
				return 2;
			}
		}

		if (argv[1][i] != '\0')
		{
			return 2;
		}
	}

	return 0;
}
#else
int main()
{
	return 0;
}
#endif
