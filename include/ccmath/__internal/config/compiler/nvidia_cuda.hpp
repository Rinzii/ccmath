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

/// Nvidia CUDA
#if (defined(__CUDACC__) || defined(__CUDA__)) && !defined(__HIP__) && !defined(__HIPCC__) && !defined(__NVCOMPILER) && !defined(__NVCOMPILER_LLVM__)
	#define CCMATH_COMPILER_NVIDIA_CUDA
	#if defined(__CUDACC_VER_MAJOR__)
		#define CCMATH_COMPILER_NVIDIA_CUDA_VER __CUDACC_VER_MAJOR__
	#elif defined(CUDA_VERSION)
		#define CCMATH_COMPILER_NVIDIA_CUDA_VER (CUDA_VERSION / 1000)
	#endif
#endif
