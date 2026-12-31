/*
 * Copyright (c) CCMath contributors
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../config/abi.hpp"

#include <stdint.h>

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace cpp
	{
		using size_t = decltype(sizeof(0));

#if defined(__INT32_TYPE__) && defined(__INT64_TYPE__) && defined(__UINT8_TYPE__) && defined(__UINT16_TYPE__) && defined(__UINT32_TYPE__) &&                   \
	defined(__UINT64_TYPE__)
		using int32_t  = __INT32_TYPE__;
		using int64_t  = __INT64_TYPE__;
		using uint8_t  = __UINT8_TYPE__;
		using uint16_t = __UINT16_TYPE__;
		using uint32_t = __UINT32_TYPE__;
		using uint64_t = __UINT64_TYPE__;
#else
		using ::int32_t;
		using ::int64_t;
		using ::uint16_t;
		using ::uint32_t;
		using ::uint64_t;
		using ::uint8_t;
#endif

		using ::int_fast32_t;
		using ::uintmax_t;
	} // namespace cpp

CCM_END_INTERNAL_NAMESPACE
