#pragma once

#include <string>
#include <type_traits>

#if defined(CCM_BENCHMARK_COMPARISONS) && defined(__GLIBC__) && defined(__linux__)
	#define CCM_BENCH_USE_GLIBC_LIBM
	#include <link.h>
#endif

#if defined(CCM_BENCH_OPENLIBM_PATH) || defined(CCM_BENCH_AOCL_PATH) || defined(CCM_BENCH_INTEL_LIBM_PATH) || defined(CCM_BENCH_MUSL_PATH)
	#define CCM_BENCH_EXTERNAL_LIBM_LOADING
#elif defined(CCM_BENCH_LLVM_LIBC_PATH) || defined(CCM_BENCH_CORE_MATH_PATH) || defined(CCM_BENCH_USE_GLIBC_LIBM) || defined(CCM_BENCH_ARM_LIBM_PATH)
	#define CCM_BENCH_EXTERNAL_LIBM_LOADING
#endif

#ifdef CCM_BENCH_EXTERNAL_LIBM_LOADING
	#include <dlfcn.h>
	#include <sys/stat.h>
#endif

namespace ccm::bench::external
{
	enum class Provider
	{
		openlibm,
		aocl,
		intel_libm,
		musl,
		glibc_libm,
		llvm_libc,
		core_math,
		arm_libm
	};

	inline const char * name(Provider provider)
	{
		switch (provider)
		{
		case Provider::openlibm	 : return "openlibm";
		case Provider::aocl		 : return "amd_libm";
		case Provider::intel_libm: return "intel_libm";
		case Provider::musl		 : return "musl";
		case Provider::glibc_libm: return "glibc_libm";
		case Provider::llvm_libc : return "llvm_libc";
		case Provider::core_math : return "core_math";
		case Provider::arm_libm	 : return "arm_libm";
		}
		return "";
	}

	template <typename Pointer>
	struct Symbol
	{
		Pointer function{};
		std::string symbol;
		std::string owner;
		std::string unavailable;
	};

	class Library
	{
	public:
		explicit Library(Provider provider) : m_provider(provider)
		{
#if defined(CCM_BENCH_OPENLIBM_PATH)
			if (provider == Provider::openlibm)
			{
				m_path = CCM_BENCH_OPENLIBM_PATH;
			}
#endif
#if defined(CCM_BENCH_AOCL_PATH)
			if (provider == Provider::aocl)
			{
				if (!__builtin_cpu_supports("avx2") || !__builtin_cpu_supports("fma"))
				{
					m_unavailable = "AMD LibM requires AVX2 and FMA";
					return;
				}

				m_path = CCM_BENCH_AOCL_PATH;
			}
#endif

#if defined(CCM_BENCH_INTEL_LIBM_PATH)
			if (provider == Provider::intel_libm)
			{
				m_path = CCM_BENCH_INTEL_LIBM_PATH;
			}
#endif
#if defined(CCM_BENCH_MUSL_PATH)
			if (provider == Provider::musl)
			{
				m_path = CCM_BENCH_MUSL_PATH;
			}
#endif
#if defined(CCM_BENCH_USE_GLIBC_LIBM)
			if (provider == Provider::glibc_libm)
			{
				m_path = "libm.so.6";
			}
#endif
#if defined(CCM_BENCH_LLVM_LIBC_PATH)
			if (provider == Provider::llvm_libc)
			{
				m_path = CCM_BENCH_LLVM_LIBC_PATH;
			}
#endif
#if defined(CCM_BENCH_CORE_MATH_PATH)
			if (provider == Provider::core_math)
			{
				m_path = CCM_BENCH_CORE_MATH_PATH;
			}
#endif
#if defined(CCM_BENCH_ARM_LIBM_PATH)
			if (provider == Provider::arm_libm)
			{
				m_path = CCM_BENCH_ARM_LIBM_PATH;
			}
#endif

			if (m_path == nullptr)
			{
				m_unavailable = std::string(name(provider)) + " is unavailable in this build";
				return;
			}

#ifdef CCM_BENCH_EXTERNAL_LIBM_LOADING
			int flags = RTLD_NOW | RTLD_LOCAL;
	#if defined(RTLD_FIRST)
			flags |= RTLD_FIRST;
	#elif defined(RTLD_DEEPBIND)
			flags |= RTLD_DEEPBIND;
	#endif
	#if defined(CCM_BENCH_INTEL_RUNTIME_PATH)
			if (provider == Provider::intel_libm)
			{
				m_intel_runtime = dlopen(CCM_BENCH_INTEL_RUNTIME_PATH, flags);
				if (m_intel_runtime == nullptr)
				{
					m_unavailable = std::string("cannot load ") + CCM_BENCH_INTEL_RUNTIME_PATH + ": " + dlerror();
					return;
				}
			}
	#endif

			m_handle = dlopen(m_path, flags);
			if (m_handle == nullptr)
			{
				m_unavailable = std::string("cannot load ") + m_path + ": " + dlerror();
				return;
			}

	#if defined(CCM_BENCH_USE_GLIBC_LIBM)
			if (provider == Provider::glibc_libm)
			{
				struct link_map * image{};
				if (dlinfo(m_handle, RTLD_DI_LINKMAP, &image) != 0 || image == nullptr || image->l_name == nullptr)
				{
					m_unavailable = "cannot identify the loaded libm.so.6";
					return;
				}

				m_path = image->l_name;
			}
	#endif
#endif
		}

		Library(const Library &)			 = delete;
		Library & operator=(const Library &) = delete;

		~Library()
		{
#ifdef CCM_BENCH_EXTERNAL_LIBM_LOADING
			if (m_handle != nullptr)
			{
				dlclose(m_handle);
			}
	#if defined(CCM_BENCH_INTEL_RUNTIME_PATH)
			if (m_intel_runtime != nullptr)
			{
				dlclose(m_intel_runtime);
			}
	#endif
#endif
		}

		template <typename Pointer>
		Symbol<Pointer> resolve(const char * c_name) const
		{
			static_assert(std::is_pointer_v<Pointer> && std::is_function_v<std::remove_pointer_t<Pointer>>);
			Symbol<Pointer> binding;
			switch (m_provider)
			{
			case Provider::aocl		: binding.symbol = std::string("amd_") + c_name; break;
			case Provider::llvm_libc: binding.symbol = std::string("ccm_llvm_") + c_name; break;
			default					: binding.symbol = c_name; break;
			}

			binding.unavailable = m_unavailable;
			if (!binding.unavailable.empty())
			{
				return binding;
			}

#ifdef CCM_BENCH_EXTERNAL_LIBM_LOADING
			dlerror();
			void * address	   = dlsym(m_handle, binding.symbol.c_str());
			const char * error = dlerror();
			if (error != nullptr || address == nullptr)
			{
				binding.unavailable = std::string(m_path) + " does not export " + binding.symbol;
				return binding;
			}

			Dl_info image{};
			struct stat requested{}, owner{};
			if (dladdr(address, &image) == 0 || image.dli_fname == nullptr || stat(m_path, &requested) != 0 || stat(image.dli_fname, &owner) != 0 ||
				requested.st_dev != owner.st_dev || requested.st_ino != owner.st_ino)
			{
				binding.unavailable = binding.symbol + " is not owned by " + m_path;
				if (image.dli_fname != nullptr)
				{
					binding.unavailable += std::string(" (resolved to ") + image.dli_fname + ")";
				}

				return binding;
			}

			binding.owner	 = image.dli_fname;
			binding.function = reinterpret_cast<Pointer>(address);
#endif
			return binding;
		}

	private:
		Provider m_provider;
		const char * m_path{};
		std::string m_unavailable;
#ifdef CCM_BENCH_EXTERNAL_LIBM_LOADING
		void * m_handle{};
#endif
#if defined(CCM_BENCH_INTEL_RUNTIME_PATH)
		void * m_intel_runtime{};
#endif
	};

	inline const Library & library(Provider provider)
	{
		if (provider == Provider::openlibm)
		{
			static const Library openlibm{Provider::openlibm};
			return openlibm;
		}

		if (provider == Provider::intel_libm)
		{
			static const Library intel_libm{Provider::intel_libm};
			return intel_libm;
		}

		if (provider == Provider::musl)
		{
			static const Library musl{Provider::musl};
			return musl;
		}

		if (provider == Provider::glibc_libm)
		{
			static const Library glibc_libm{Provider::glibc_libm};
			return glibc_libm;
		}

		if (provider == Provider::llvm_libc)
		{
			static const Library llvm_libc{Provider::llvm_libc};
			return llvm_libc;
		}

		if (provider == Provider::core_math)
		{
			static const Library core_math{Provider::core_math};
			return core_math;
		}

		if (provider == Provider::arm_libm)
		{
			static const Library arm_libm{Provider::arm_libm};
			return arm_libm;
		}

		static const Library aocl{Provider::aocl};
		return aocl;
	}
} // namespace ccm::bench::external

#undef CCM_BENCH_EXTERNAL_LIBM_LOADING
#undef CCM_BENCH_USE_GLIBC_LIBM
