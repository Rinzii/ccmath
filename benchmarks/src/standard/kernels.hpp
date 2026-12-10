#pragma once

#ifdef CCM_BENCHMARK_COMPARISONS
	#include "shared/external_libm.hpp"
#endif

#include <array>
#include <cstddef>
#include <string>

namespace ccm::bench::standard
{
	using Planes = std::array<void *, 6>;
	using Kernel = void (*)(const Planes *, Planes *, std::size_t);

	using NativeAddress = void (*)();

	struct NativeBatch
	{
		const Planes & planes;
		NativeAddress address;
	};

	struct NativeBinding
	{
		NativeAddress address;
		std::string symbol, owner, unavailable;
	};

	using NativeKernel = void (*)(const NativeBatch *, Planes *, std::size_t);

#ifdef CCM_BENCHMARK_COMPARISONS
	template <typename Pointer>
	NativeBinding resolve_native(external::Provider provider, const char * name)
	{
		const auto binding = external::library(provider).resolve<Pointer>(name);
		return {reinterpret_cast<NativeAddress>(binding.function), binding.symbol, binding.owner, binding.unavailable};
	}

	struct MpfrBatch;
	using MpfrKernel = void (*)(const MpfrBatch *, Planes *, std::size_t);
	using Prepare	 = MpfrBatch (*)(const Planes &, std::size_t);

	struct HeaderPeer
	{
		const char * symbol;
		const char * unavailable;
		Kernel kernel;
	};

	struct NativePeer
	{
		const char * symbol;
		const char * unavailable;
		NativeBinding (*resolve)(external::Provider, const char *);
		NativeKernel kernel;
	};
#endif

	struct Type
	{
		std::size_t native_bytes;
		std::size_t wire_bytes;
	};

	struct FamilyRegistration;

	struct Function
	{
		const FamilyRegistration & registration;
		const char * name;
		const char * display_name;
		const char * precision;
		const char * metadata;
		std::size_t arity;
		std::size_t results;
		std::array<Type, 6> inputs;
		std::array<Type, 6> outputs;
		Kernel ccmath_public;
#ifdef CCM_BENCHMARK_COMPARISONS
		const char * mpfr_function;
		const char * mpfr_unavailable;
		Prepare prepare;
		MpfrKernel reference;
		std::array<NativePeer, 2> native;
		std::array<HeaderPeer, 2> headers;
#endif
	};

	extern const Function functions[];
	extern const std::size_t function_count;
} // namespace ccm::bench::standard
