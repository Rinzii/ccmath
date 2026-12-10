#pragma once

#include <string>
#include <type_traits>

#if defined(CCM_BENCH_OPENLIBM_PATH) || defined(CCM_BENCH_AOCL_PATH)
	#include <dlfcn.h>
	#include <sys/stat.h>
#endif

namespace ccm::bench::external
{
	enum class Provider
	{
		openlibm,
		aocl
	};

	inline const char * name(Provider provider)
	{
		return provider == Provider::openlibm ? "openlibm" : "amd_libm";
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

			if (m_path == nullptr)
			{
				m_unavailable = std::string(name(provider)) + " is unavailable in this build";
				return;
			}

#if defined(CCM_BENCH_OPENLIBM_PATH) || defined(CCM_BENCH_AOCL_PATH)
			int flags = RTLD_NOW | RTLD_LOCAL;
	#if defined(RTLD_FIRST)
			flags |= RTLD_FIRST;
	#elif defined(RTLD_DEEPBIND)
			flags |= RTLD_DEEPBIND;
	#endif
			m_handle = dlopen(m_path, flags);
			if (m_handle == nullptr)
			{
				m_unavailable = std::string("cannot load ") + m_path + ": " + dlerror();
			}
#endif
		}

		Library(const Library &)			 = delete;
		Library & operator=(const Library &) = delete;

		~Library()
		{
#if defined(CCM_BENCH_OPENLIBM_PATH) || defined(CCM_BENCH_AOCL_PATH)
			if (m_handle != nullptr)
			{
				dlclose(m_handle);
			}
#endif
		}

		template <typename Pointer>
		Symbol<Pointer> resolve(const char * c_name) const
		{
			static_assert(std::is_pointer_v<Pointer> && std::is_function_v<std::remove_pointer_t<Pointer>>);
			Symbol<Pointer> binding;
			binding.symbol		= m_provider == Provider::aocl ? std::string("amd_") + c_name : c_name;
			binding.unavailable = m_unavailable;
			if (!binding.unavailable.empty())
			{
				return binding;
			}

#if defined(CCM_BENCH_OPENLIBM_PATH) || defined(CCM_BENCH_AOCL_PATH)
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
#if defined(CCM_BENCH_OPENLIBM_PATH) || defined(CCM_BENCH_AOCL_PATH)
		void * m_handle{};
#endif
	};

	inline const Library & library(Provider provider)
	{
		if (provider == Provider::openlibm)
		{
			static const Library openlibm{Provider::openlibm};
			return openlibm;
		}

		static const Library aocl{Provider::aocl};
		return aocl;
	}
} // namespace ccm::bench::external
