#pragma once

#ifdef CCM_BENCHMARK_COMPARISONS
	#include "shared/external_libm.hpp"
#endif

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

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
		NativeAddress baseline{};
	};

	using NativeKernel = void (*)(const NativeBatch *, Planes *, std::size_t);

#ifdef CCM_BENCHMARK_COMPARISONS
	template <typename Pointer, Pointer Baseline = nullptr>
	NativeBinding resolve_native(external::Provider provider, const char * name)
	{
		const auto binding = external::library(provider).resolve<Pointer>(name);
		return {
			reinterpret_cast<NativeAddress>(binding.function), binding.symbol, binding.owner, binding.unavailable, reinterpret_cast<NativeAddress>(Baseline)};
	}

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
		const char * adapter{};
		const char * entry{};
	};

	inline constexpr std::array native_providers{external::Provider::aocl,
												 external::Provider::openlibm,
												 external::Provider::intel_libm,
												 external::Provider::musl,
												 external::Provider::llvm_libc,
												 external::Provider::glibc_libm,
												 external::Provider::core_math,
												 external::Provider::arm_libm};
	inline constexpr std::array header_variants{
		"boost_math",
	#ifdef CCM_BENCH_HAS_GCEM
		"gcem",
	#endif
	#ifndef CCM_BENCH_SUITE
		"ccmath_generic",
	#endif
	};
#endif

	struct Type
	{
		std::size_t native_bytes;
		std::size_t wire_bytes;
	};

	struct Profile
	{
		std::string_view name;
		std::size_t count;
	};

	extern const volatile std::size_t dependency_mask;

	struct Function
	{
		const char * name;
		const char * precision;
		const char * metadata;
		const char * source_expression;
		std::size_t arity;
		std::size_t results;
		std::array<Type, 6> inputs;
		std::array<Type, 6> outputs;
		std::span<const Profile> profiles;
		const char * variant;
		const char * category;
		bool latency;
		Kernel implementation;
#ifdef CCM_BENCHMARK_COMPARISONS
		std::array<NativePeer, native_providers.size()> native;
		std::array<HeaderPeer, header_variants.size()> headers;
#endif
	};

	extern const Function functions[];
	extern const std::size_t function_count;
} // namespace ccm::bench::standard
