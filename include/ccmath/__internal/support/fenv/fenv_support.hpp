/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Code borrowed from LLVM with heavy modifications done for ccmath to allow for both cross-platform and cross-compiler support.
// https://github.com/llvm/llvm-project/

#pragma once

#include "ccmath/__internal/config/errno_constants.hpp"
#include "ccmath/__internal/predef/attributes/never_inline.hpp"
#include "ccmath/__internal/support/fenv/host_fenv.hpp"
#include "ccmath/__internal/support/fenv/rounding_mode.hpp"
#include "ccmath/__internal/support/is_constant_evaluated.hpp"

#include <cerrno>
#include <cstdint>

#if defined(_MSC_VER) && !defined(__clang__)
	#include "ccmath/__internal/predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

#if !defined(__FAST_MATH__) && !defined(CCM_CONFIG_DISABLE_ERRNO)
	#if defined(_GNU_SOURCE) || defined(__GLIBC__) || defined(__ANDROID__)
extern "C" int * __errno_location(void) __attribute__((__nothrow__, __const__));
	#endif
#endif

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fenv::detail
{

	CCM_NEVER_INLINE inline void write_errno([[maybe_unused]] int err) noexcept
	{
#if !defined(__FAST_MATH__) && !defined(CCM_CONFIG_DISABLE_ERRNO)
	#if defined(_GNU_SOURCE) || defined(__GLIBC__) || defined(__ANDROID__)
		volatile int * const loc = __errno_location();
		*loc					 = err;
	#else
		volatile int * const loc = &errno;
		*loc					 = err;
	#endif
	#if defined(__GNUC__) || defined(__clang__)
		__asm__ __volatile__("" : : "r"(loc) : "memory"); // NOLINT(hicpp-no-assembler)
	#endif
#endif
	}

} // namespace ccm::_internal::support::fenv::detail

/// \endcond

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fenv
{

	enum class ccm_math_err_mode : std::uint8_t
	{
		eErrno		 = 1,
		eErrnoExcept = 2,
	};

	constexpr bool is_errno_enabled()
	{
#if defined(__FAST_MATH__) || defined(CCM_CONFIG_DISABLE_ERRNO)
		return false;
#else
		return true;
#endif
	}

	// Helper function to convert the enum class to an integer to enable bitwise operations.
	constexpr int get_mode(ccm_math_err_mode mode)
	{
		return static_cast<int>(mode);
	}

	constexpr int ccm_math_err_handling()
	{
#if defined(__FAST_MATH__) || defined(CCM_CONFIG_DISABLE_ERRNO)
		return 0;
#else
	#if defined(__NO_MATH_ERRNO__)
		int mode = get_mode(ccm_math_err_mode::eErrnoExcept);
	#elif defined(__NVPTX__) || defined(__AMDGPU__)
		int mode = get_mode(ccm_math_err_mode::eErrno);
	#else
		int mode = get_mode(ccm_math_err_mode::eErrno) | get_mode(ccm_math_err_mode::eErrnoExcept);
	#endif
	#if !defined(CCM_CONFIG_HAS_FENV)
		// No host floating-point environment, so fp-exception signaling is not available. errno
		// writes stay on, since they go through <cerrno> and do not need the fenv.
		mode &= ~get_mode(ccm_math_err_mode::eErrnoExcept);
	#endif
		return mode;
#endif
	}

	// ReSharper disable once CppDFAConstantFunctionResult
	constexpr int set_except_if_required(const int excepts)
	{
		if (is_constant_evaluated())
		{
			return 0;
		} // We cannot raise fenv exceptions in a constexpr context. So we return.

		if constexpr (is_errno_enabled())
		{
			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				return host::set_except(excepts);
			}
		}

		// ReSharper disable once CppDFAUnreachableCode // This is unreachable code if the above constexpr if statement is true which is desired.
		return 0;
	}

	constexpr int raise_except_if_required(const int excepts)
	{
		if (is_constant_evaluated())
		{
			return 0;
		} // We cannot raise fenv exceptions in a constexpr context. So we return.
		if constexpr (is_errno_enabled())
		{
			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				return host::raise_except(excepts);
			}
		}

		// ReSharper disable once CppDFAUnreachableCode // This is unreachable code if the above constexpr if statement is true which is desired.
		return 0;
	}

	constexpr void set_errno_if_required(const int err)
	{
		if (is_constant_evaluated())
		{
#ifndef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
			// A nonzero error needs a runtime call even on hosts that disable math errno by default.
			if (err != 0)
			{
				detail::write_errno(err);
			}
#endif
			return;
		}

		if constexpr (!is_errno_enabled())
		{
			return;
		}

		if ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrno)) != 0)
		{
			detail::write_errno(err);
		}
	}

} // namespace ccm::_internal::support::fenv

/// \endcond

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif
