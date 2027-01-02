/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/*
 * Currently supported compilers:
 * - MSVC
 * - Clang-CL
 * - Intel DPC++
 * - Nvidia HPC SDK
 * - Nvidia CUDA
 * - AMD HIP
 * - AMD AOCC
 * - EDG
 * - Emscripten
 * - Apple Clang
 * - Clang
 * - GCC
 */

#pragma once

#include "../support/integral_constant.hpp"
#include "abi.hpp"
#include "compiler/amd_aocc.hpp" // IWYU pragma: keep
#include "compiler/amd_hip.hpp"
#include "compiler/apple_clang.hpp"
#include "compiler/clang.hpp"
#include "compiler/clang_based.hpp"
#include "compiler/clang_cl.hpp"
#include "compiler/edg.hpp"
#include "compiler/emscripten.hpp"
#include "compiler/gcc.hpp"
#include "compiler/intel.hpp"
#include "compiler/msvc.hpp"
#include "compiler/nvidia_cuda.hpp"
#include "compiler/nvidia_hpc.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace platform
	{
		// NOLINTNEXTLINE
		enum class compiler
		{
			eUnknown,
			eGCC,
			eClang,
			eMSVC,
			eClangCL,
			eIntel,
			eNvidiaHPC,
			eNvidiaCUDA,
			eAmdHIP,
			eAppleClang,
			eAmdAOCC,
			eEDG,
			eEmscripten,
		};

#ifdef CCMATH_COMPILER_NVIDIA_HPC
		inline constexpr auto current_compiler = compiler::eNvidiaHPC;
#elif defined(CCMATH_COMPILER_AMD_HIP)
		inline constexpr auto current_compiler = compiler::eAmdHIP;
#elif defined(CCMATH_COMPILER_NVIDIA_CUDA)
		inline constexpr auto current_compiler = compiler::eNvidiaCUDA;
#elif defined(CCMATH_COMPILER_INTEL)
		inline constexpr auto current_compiler = compiler::eIntel;
#elif defined(CCMATH_COMPILER_AMD_AOCC)
		inline constexpr auto current_compiler = compiler::eAmdAOCC;
#elif defined(CCMATH_COMPILER_EDG)
		inline constexpr auto current_compiler = compiler::eEDG;
#elif defined(CCMATH_COMPILER_EMSCRIPTEN)
		inline constexpr auto current_compiler = compiler::eEmscripten;
#elif defined(CCMATH_COMPILER_CLANG_CL)
		inline constexpr auto current_compiler = compiler::eClangCL;
#elif defined(CCMATH_COMPILER_MSVC)
		inline constexpr auto current_compiler = compiler::eMSVC;
#elif defined(CCMATH_COMPILER_APPLE_CLANG)
		inline constexpr auto current_compiler = compiler::eAppleClang;
#elif defined(CCMATH_COMPILER_CLANG)
		inline constexpr auto current_compiler = is_amd_aocc ? compiler::eAmdAOCC : compiler::eClang;
#elif defined(CCMATH_COMPILER_GCC)
		inline constexpr auto current_compiler = compiler::eGCC;
#else
	#define CCMATH_COMPILER_UNKNOWN 1
		inline constexpr auto current_compiler = compiler::eUnknown;
#endif

		template <compiler Compiler>
		struct native_compiler : support::traits::bool_constant<Compiler == current_compiler>
		{};
	} // namespace platform

CCM_END_INTERNAL_NAMESPACE

/// \endcond
