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

#if defined(__riscv) && defined(__riscv_xlen) && __riscv_xlen == 64
	#define CCM_TARGET_ARCH_RISCV64 1
#endif
