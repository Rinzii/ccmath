/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "rounding_mode.hpp"

#include <gtest/gtest.h>

#include <ccmath/__internal/predef/optimization.hpp> // IWYU pragma: keep
#include <ccmath/__internal/support/fenv/fenv_support.hpp>

#include <array>
#include <cfenv>
#include <cstdio>

namespace ccm::test
{
	enum class RoundingModeKind
	{
		Nearest,
		Upward,
		Downward,
		TowardZero,
	};

#ifdef CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY
	inline constexpr std::array<int, 1> kStdRoundingModes = {FE_TONEAREST};
#else
	inline constexpr std::array<int, 4> kStdRoundingModes = {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO};
#endif

#if defined(CCM_CONFIG_DISABLE_FENV) || defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY)
	inline constexpr std::array<int, 1> kCcmathRoundingModes = {FE_TONEAREST};
#else
	inline constexpr std::array<int, 4> kCcmathRoundingModes = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
#endif

	inline constexpr const char * RoundingModeName(int rounding_mode)
	{
		switch (rounding_mode)
		{
		case FE_TONEAREST : return "FE_TONEAREST";
		case FE_UPWARD	  : return "FE_UPWARD";
		case FE_DOWNWARD  : return "FE_DOWNWARD";
		case FE_TOWARDZERO: return "FE_TOWARDZERO";
		default			  : return "unknown";
		}
	}

	inline RoundingModeKind ToRoundingModeKind(int rounding_mode)
	{
		switch (rounding_mode)
		{
		case FE_UPWARD	  : return RoundingModeKind::Upward;
		case FE_DOWNWARD  : return RoundingModeKind::Downward;
		case FE_TOWARDZERO: return RoundingModeKind::TowardZero;
		default			  : return RoundingModeKind::Nearest;
		}
	}

	inline bool FenvIsSupported()
	{
		const int saved = std::fegetround();

		for (int mode : kStdRoundingModes)
		{
			if (!TrySetRoundingMode(mode))
			{
				std::fesetround(saved);
				return false;
			}
		}

		std::fesetround(saved);
		return true;
	}

	class ScopedFenvEnvironment
	{
	public:
		ScopedFenvEnvironment() : active_(std::fegetenv(&saved_) == 0) {}

		ScopedFenvEnvironment(const ScopedFenvEnvironment &)			 = delete;
		ScopedFenvEnvironment & operator=(const ScopedFenvEnvironment &) = delete;

		~ScopedFenvEnvironment()
		{
			if (active_)
			{
				std::fesetenv(&saved_);
			}
		}

		[[nodiscard]] bool active() const
		{
			return active_;
		}

	private:
		std::fenv_t saved_{};
		bool active_;
	};

	constexpr bool ReportsFenvExceptions()
	{
		using namespace ccm::_internal::support::fenv;
		return (ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0;
	}

	inline bool ClearFenvExceptions()
	{
		return std::feclearexcept(FE_ALL_EXCEPT) == 0;
	}

	inline int CurrentFenvExceptions()
	{
		return std::fetestexcept(FE_ALL_EXCEPT);
	}

	/// LLVM-libc-style RAII wrapper. Restores the previous mode on destruction.
	class ForceRoundingMode
	{
	public:
		explicit ForceRoundingMode(int rounding_mode) : scope_(rounding_mode) {}

		[[nodiscard]] bool succeeded() const
		{
			return scope_.active();
		}

		explicit operator bool() const
		{
			return scope_.active();
		}

	private:
		ScopedRoundingMode scope_;
	};

	template <typename Fn>
	void ForEachRoundingMode(Fn && fn)
	{
		for (int mode : kStdRoundingModes)
		{
			SCOPED_TRACE(RoundingModeName(mode));
			ScopedRoundingMode scope(mode);
			if (!scope.active())
			{
				ADD_FAILURE() << "failed to set " << RoundingModeName(mode);
				continue;
			}

			fn(mode);
		}
	}

	template <typename Fn>
	void ForEachRoundingModeOrSkip(Fn && fn)
	{
		if (!FenvIsSupported())
		{
			GTEST_SKIP() << "floating-point rounding modes are not supported on this platform";
		}

		ForEachRoundingMode(std::forward<Fn>(fn));
	}

} // namespace ccm::test
