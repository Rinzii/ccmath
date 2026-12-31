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

#ifdef __APPLE__
	#if __has_include(<TargetConditionals.h>)
		#include <TargetConditionals.h>
	#endif

	// Apple family of operating systems.

	// Check that what we plan to define is not already defined
	#ifdef CCM_TARGET_PLATFORM_APPLE
		#undef CCM_TARGET_PLATFORM_APPLE
	#endif
	#ifdef CCM_TARGET_PLATFORM_POSIX
		#undef CCM_TARGET_PLATFORM_POSIX
	#endif

	#define CCM_TARGET_PLATFORM_APPLE 1
	#define CCM_TARGET_PLATFORM_POSIX 1

	// iPhone
	// TARGET_OS_IPHONE will be defined on gcc.
	#if defined(__IPHONE__) || defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
		#define CCMATH_IPHONE_TARGET 1
	#elif (defined(TARGET_IPHONE_SIMULATOR) && TARGET_IPHONE_SIMULATOR) || (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
		#define CCMATH_IPHONE_TARGET 1
	#endif

	#ifdef CCMATH_IPHONE_TARGET
		#undef CCMATH_IPHONE_TARGET

		// Check that what we plan to define is not already defined
		#ifdef CCM_TARGET_PLATFORM_IPHONE
			#undef CCM_TARGET_PLATFORM_IPHONE
		#endif
		#define CCM_TARGET_PLATFORM_IPHONE		   1
		#define CCM_TARGET_POSIX_THREADS_AVAILABLE 1

		#ifdef CCM_TARGET_PLATFORM_MOBILE
			#undef CCM_TARGET_PLATFORM_MOBILE
		#endif
		#define CCM_TARGET_PLATFORM_MOBILE 1

		#if (defined(TARGET_OS_IOS) && TARGET_OS_IOS) || defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
			#define CCM_TARGET_PLATFORM_IOS 1
		#endif

		#if (defined(TARGET_OS_SIMULATOR) && TARGET_OS_SIMULATOR) || (defined(TARGET_IPHONE_SIMULATOR) && TARGET_IPHONE_SIMULATOR)
			#define CCM_TARGET_PLATFORM_SIMULATOR 1
		#elif defined(__is_target_environment)
			#if __is_target_environment(simulator)
				#define CCM_TARGET_PLATFORM_SIMULATOR 1
			#endif
		#endif

	// Macintosh OSX
	// __MACH__ is defined by the GCC compiler.
	#elif defined(__MACH__)

		// Check that what we plan to define is not already defined
		#ifdef CCM_TARGET_PLATFORM_OSX
			#undef CCM_TARGET_PLATFORM_OSX
		#endif
		#ifdef CCM_TARGET_PLATFORM_UNIX
			#undef CCM_TARGET_PLATFORM_UNIX
		#endif
		#ifdef CCM_TARGET_PLATFORM_POSIX
			#undef CCM_TARGET_PLATFORM_POSIX
		#endif

		#define CCM_TARGET_PLATFORM_OSX	  1
		#define CCM_TARGET_PLATFORM_UNIX  1
		#define CCM_TARGET_PLATFORM_POSIX 1

		#ifdef CCM_TARGET_PLATFORM_DESKTOP
			#undef CCM_TARGET_PLATFORM_DESKTOP
		#endif

		#define CCM_TARGET_PLATFORM_DESKTOP 1
	#else
		#error Unknown Apple platform
	#endif
#endif
