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

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::traits
	{
		bool floating_parameter(const volatile float *);
		bool floating_parameter(const volatile double *);
		bool floating_parameter(const volatile long double *);

#ifdef __STDCPP_FLOAT16_T__
		bool floating_parameter(const volatile _Float16 *);
#endif
#ifdef __STDCPP_FLOAT32_T__
		bool floating_parameter(const volatile _Float32 *);
#endif
#ifdef __STDCPP_FLOAT64_T__
		bool floating_parameter(const volatile _Float64 *);
#endif
#ifdef __STDCPP_FLOAT128_T__
		bool floating_parameter(const volatile _Float128 *);
#endif
#ifdef __STDCPP_BFLOAT16_T__
		bool floating_parameter(const volatile decltype(0.0bf16) *);
#endif
#if defined(__SIZEOF_FLOAT128__) || defined(__FLOAT128__)
		bool floating_parameter(const volatile __float128 *);
#endif

		template <typename T>
		using enable_if_floating_t = decltype(traits::floating_parameter(static_cast<const volatile T *>(nullptr)));
	} // namespace support::traits

CCM_END_INTERNAL_NAMESPACE
