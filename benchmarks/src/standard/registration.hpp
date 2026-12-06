#pragma once

#include "kernels.hpp"

#include <benchmark/benchmark.h>

#include <string>

#ifdef CODSPEED_ENABLED
	#define CCM_STANDARD_SOURCE CUR_FILE
#else
	#define CCM_STANDARD_SOURCE ""
#endif

namespace ccm::bench::standard
{
	struct Row
	{
		std::string name;
		const Function * function;
		std::string variant;
		const char * provider;
		const char * category;
		NativeBinding binding{};
		NativeKernel native	   = nullptr;
		std::string references = "{}";
		Kernel header		   = nullptr;
	};

	void measure(benchmark::State & state, const Row & row);

	struct FamilyRegistration
	{
		std::string source;
		void (*add)(const std::string &, const Row &);
	};
} // namespace ccm::bench::standard
