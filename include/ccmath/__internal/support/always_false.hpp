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

#include "../config/abi.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support
	{
		// Defer static_assert. See https://cplusplus.github.io/CWG/issues/2518.html and https://artificial-mind.net/blog/2020/10/03/always-false
		template <typename...>
		inline constexpr bool always_false = false;
	} // namespace support

CCM_END_INTERNAL_NAMESPACE

/// \endcond
