#pragma once

#include <benchmark/benchmark.h>

#include <cfenv>
#include <cstdint>
#include <ostream>
#include <stdexcept>

#if defined(__SSE__)
	#include <xmmintrin.h>
#endif

namespace ccm::bench
{
	struct BenchmarkEnvironment
	{
		const char * rounding;
		int ftz;
		int daz;
		std::uint64_t control;
	};

	inline BenchmarkEnvironment benchmark_environment()
	{
		const char * rounding = "unknown";
		switch (std::fegetround())
		{
		case FE_TONEAREST : rounding = "nearest"; break;
		case FE_DOWNWARD  : rounding = "downward"; break;
		case FE_UPWARD	  : rounding = "upward"; break;
		case FE_TOWARDZERO: rounding = "toward_zero"; break;
		}

#if defined(__SSE__)
		const auto control = _mm_getcsr();
		return {rounding, static_cast<int>((control >> 15U) & 1U), static_cast<int>((control >> 6U) & 1U), control};
#elif defined(__aarch64__)
		std::uint64_t control;
		asm volatile("mrs %0, fpcr" : "=r"(control));
		const bool fz  = (control & (1ULL << 24U)) != 0;
		const bool ah  = (control & 2U) != 0;
		const bool fiz = (control & 1U) != 0;
		return {rounding, fz, fiz || (!ah && fz), control};
#else
		return {rounding, -1, -1, 0};
#endif
	}

	inline void check_environment()
	{
		const auto environment = benchmark_environment();
		if (std::fegetround() != FE_TONEAREST || environment.ftz == 1 || environment.daz == 1)
		{
			throw std::runtime_error("benchmark requires round-to-nearest and gradual underflow");
		}
	}

#if defined(CODSPEED_ENABLED)
	inline constexpr auto timing_backend = "codspeed";
#else
	inline constexpr auto timing_backend = "google_benchmark";
#endif

	inline const char * json_flag(int flag)
	{
		return flag < 0 ? "null" : (flag == 1 ? "true" : "false");
	}

	inline void add_environment_context()
	{
		const auto environment = benchmark_environment();
		benchmark::AddCustomContext("timing_backend", timing_backend);
		benchmark::AddCustomContext("rounding", environment.rounding);
		benchmark::AddCustomContext("ftz", json_flag(environment.ftz));
		benchmark::AddCustomContext("daz", json_flag(environment.daz));
	}

	inline void write_environment(std::ostream & output)
	{
		const auto environment = benchmark_environment();
		output << "\"timing_backend\":\"" << timing_backend << "\",\"rounding\":\"" << environment.rounding << "\",\"ftz\":" << json_flag(environment.ftz)
			   << ",\"daz\":" << json_flag(environment.daz) << ",\"fp_control_register\":";
		if (environment.ftz < 0)
		{
			output << "null";
		}
		else
		{
			output << environment.control;
		}
	}
} // namespace ccm::bench
