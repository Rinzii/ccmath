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

#include "../../config/abi.hpp"
#include "../../config/errno_constants.hpp" // IWYU pragma: keep
#include "../../cpp/cstdint.hpp"
#include "../../predef/attributes/never_inline.hpp"
#include "../../predef/inline_asm.hpp"
#include "../../predef/optimization.hpp"
#include "../is_constant_evaluated.hpp"
#include "host_fenv.hpp"
#include "rounding_mode.hpp"

#include <cerrno>

#if defined(CCM_CONFIG_HAS_FENV) && !defined(CCM_MATH_HAS_NO_EXCEPT)
	#define CCMATH_HAS_FENV_EXCEPTIONS 1
#endif

#if defined(_MSC_VER) && !defined(__clang__)
	#include "../../predef/compiler_suppression/msvc_compiler_suppression.hpp"
CCM_DISABLE_MSVC_WARNING(4702) // 4702: unreachable code
#endif

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fenv::detail
	{
#if (!defined(__SSE2_MATH__) && !defined(_M_X64) && !defined(_M_IX86)) || defined(_M_ARM64EC)
		CCM_NEVER_INLINE
#endif
		inline void write_errno([[maybe_unused]] int err) noexcept
		{
#if !defined(__FAST_MATH__) && !defined(CCM_MATH_HAS_NO_ERRNO)
			volatile int * const loc = &errno;
			*loc					 = err;
	#ifdef CCM_INLINE_ASM
			CCM_INLINE_ASM("" : : "r"(loc) : "memory"); // NOLINT(hicpp-no-assembler)
	#endif
#endif
		}
	} // namespace support::fenv::detail

CCM_END_INTERNAL_NAMESPACE

/// \endcond

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fenv
	{
		enum class ccm_math_err_mode : cpp::uint8_t
		{
			eErrno		 = 1,
			eErrnoExcept = 2,
		};

		constexpr bool is_errno_enabled()
		{
#if defined(__FAST_MATH__) || defined(CCM_MATH_HAS_NO_ERRNO)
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
#ifdef __FAST_MATH__
			return 0;
#else
	#ifdef __NO_MATH_ERRNO__
			int mode = get_mode(ccm_math_err_mode::eErrnoExcept);
	#elif defined(__NVPTX__) || defined(__AMDGPU__)
			int mode = get_mode(ccm_math_err_mode::eErrno);
	#else
			int mode = get_mode(ccm_math_err_mode::eErrno) | get_mode(ccm_math_err_mode::eErrnoExcept);
	#endif
	#ifdef CCM_MATH_HAS_NO_ERRNO
			mode &= ~get_mode(ccm_math_err_mode::eErrno);
	#endif
	#ifndef CCMATH_HAS_FENV_EXCEPTIONS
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

			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				return host::set_except(excepts);
			}

			// ReSharper disable once CppUnreachableCode // This is unreachable code if the above constexpr if statement is true which is desired.
			return 0;
		}

		// Even x87 has to round 1 + 2^-100 so we can raise inexact without underflow.
		inline void raise_inexact_if_required() noexcept
		{
			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				const volatile float tiny				= 0x1p-100F;
				[[maybe_unused]] volatile float rounded = 1.0F + tiny;
			}
		}

		constexpr int raise_except_if_required(const int excepts)
		{
			if (is_constant_evaluated())
			{
				// We cannot raise fenv exceptions in a constexpr context. So we return.
				return 0;
			}

			if constexpr ((ccm_math_err_handling() & get_mode(ccm_math_err_mode::eErrnoExcept)) != 0)
			{
				return host::raise_except(excepts);
			}

			// ReSharper disable once CppUnreachableCode // This is unreachable code if the above constexpr if statement is true which is desired.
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
			// ReSharper disable once CppUnreachableCode
			{
				detail::write_errno(err);
			}
		}

		constexpr void report_error(int err, int excepts)
		{
			set_errno_if_required(err);
			raise_except_if_required(excepts);
		}
	} // namespace support::fenv

CCM_END_INTERNAL_NAMESPACE

/// \endcond

#if defined(_MSC_VER) && !defined(__clang__)
CCM_RESTORE_MSVC_WARNING()
#endif
