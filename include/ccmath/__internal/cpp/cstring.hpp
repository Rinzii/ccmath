/*
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../config/abi.hpp"
#include "../predef/has_builtin.hpp"
#include "cstdint.hpp"

#if !CCM_HAS_BUILTIN(__builtin_memcpy) || !CCM_HAS_BUILTIN(__builtin_memset)
	#include <cstring>
#endif

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace cpp
	{
#if CCM_HAS_BUILTIN(__builtin_memcpy)
		inline void * memcpy(void * destination, const void * source, size_t count) noexcept
		{
			return __builtin_memcpy(destination, source, count);
		}
#else
		using std::memcpy;
#endif

#if CCM_HAS_BUILTIN(__builtin_memset)
		inline void * memset(void * destination, int value, size_t count) noexcept
		{
			return __builtin_memset(destination, value, count);
		}
#else
		using std::memset;
#endif
	} // namespace cpp

CCM_END_INTERNAL_NAMESPACE
