#pragma once

#include "bench/bench_common.hpp"

#if defined(__linux__) && defined(__GLIBC__)
	#include <dlfcn.h>
	#include <link.h>
	#include <sys/stat.h>
#endif

namespace ccm::showcase
{
	inline auto * compare_library(const std::string & label, const char * file, const char * symbol)
	{
#if defined(__linux__) && defined(__GLIBC__)
		if (file)
		{
			if (void * handle = dlopen(file, RTLD_NOW | RTLD_LOCAL))
			{
				void * address = dlsym(handle, symbol);
				link_map * module{};
				Dl_info owner{};
				struct stat requested{}, resolved{};
				if (address && dlinfo(handle, RTLD_DI_LINKMAP, &module) == 0 && module && module->l_name && dladdr(address, &owner) && owner.dli_fname &&
					stat(module->l_name, &requested) == 0 && stat(owner.dli_fname, &resolved) == 0 && requested.st_dev == resolved.st_dev &&
					requested.st_ino == resolved.st_ino)
				{
					return compare(label, reinterpret_cast<unary_function>(address));
				}

				dlclose(handle);
			}
		}
#else
		static_cast<void>(file);
		static_cast<void>(symbol);
#endif
		return benchmark::RegisterBenchmark(label,
											[](benchmark::State & state)
											{
												state.SkipWithMessage("External function unavailable");
											});
	}

#if defined(CCM_BENCH_LLVM_LIBC_PATH)
	inline constexpr const char * llvm_library = CCM_BENCH_LLVM_LIBC_PATH;
#else
	inline constexpr const char * llvm_library = nullptr;
#endif
} // namespace ccm::showcase
