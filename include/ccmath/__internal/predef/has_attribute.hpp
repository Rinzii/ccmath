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

#ifndef CCM_HAS_CPP_ATTR
	#ifdef __has_cpp_attribute
		#define CCM_HAS_CPP_ATTR(x) __has_cpp_attribute(x)
	#else
		#define CCM_HAS_CPP_ATTR(x) 0
	#endif
#endif

///
/// \def CCM_HAS_ATTR(x)
/// \brief This will check if a compiler has a specific attribute for GCC and Clang-based compilers.
/// \note  Currently only supports GCC and Clang-based compilers.
/// \note  This macro handles specifically checking for cpp attributes.
/// \param x The attribute to check for.
/// \return True if the compiler has the attribute, false otherwise.
///
#ifndef CCM_HAS_ATTR
	#if defined(__GNUC__) || defined(__clang__)
		#ifdef __has_attribute // Check if the compiler has __has_attribute() support.
			// This will check if the compiler has a specific attribute. Only works for GCC- and Clang-based compilers.
			#define CCM_HAS_ATTR(x) __has_attribute(x)
		#elif defined(__has_cpp_attribute) // Attempt to fall back to __has_cpp_attribute if __has_attribute is not defined.
		// This will check if the compiler has a specific attribute. Only works for GCC and Clang based compilers.
			#define CCM_HAS_ATTR(x) __has_cpp_attribute(x)
		#elif defined(__has_c_attribute) // Attempt to fall back to __has_c_attribute if __has_cpp_attribute is not defined.
		// This will check if the compiler has a specific attribute. Only works for GCC and Clang based compilers.
			#define CCM_HAS_ATTR(x) __has_c_attribute(x)
		#else
		// If the compiler doesn't have __has_cpp_attribute() then we can't check for attributes in C++.
			#define CCM_HAS_ATTR(x) 0
		#endif
	#else
	// If not on a GCC or Clang based compiler then this macro does nothing.
		#define CCM_HAS_ATTR(x) 0
	#endif
#endif

/**
 * \brief Checks the compiler's __declspec probe or known native MSVC attributes.
 */
#ifndef CCM_HAS_DECLSPEC_ATTR
	#ifdef __has_declspec_attribute
		#define CCM_HAS_DECLSPEC_ATTR(x) __has_declspec_attribute(x)
	#elif defined(_MSC_VER) && !defined(__clang__)
		#define CCM_DETAIL_DECLSPEC_align		0, 1
		#define CCM_DETAIL_DECLSPEC_allocate	0, 1
		#define CCM_DETAIL_DECLSPEC_allocator	0, 1
		#define CCM_DETAIL_DECLSPEC_code_seg	0, 1
		#define CCM_DETAIL_DECLSPEC_deprecated	0, 1
		#define CCM_DETAIL_DECLSPEC_dllexport	0, 1
		#define CCM_DETAIL_DECLSPEC_dllimport	0, 1
		#define CCM_DETAIL_DECLSPEC_empty_bases 0, 1
		#define CCM_DETAIL_DECLSPEC_noalias		0, 1
		#define CCM_DETAIL_DECLSPEC_noinline	0, 1
		#define CCM_DETAIL_DECLSPEC_noreturn	0, 1
		#define CCM_DETAIL_DECLSPEC_nothrow		0, 1
		#define CCM_DETAIL_DECLSPEC_novtable	0, 1
		#define CCM_DETAIL_DECLSPEC_property	0, 1
		#define CCM_DETAIL_DECLSPEC_restrict	0, 1
		#define CCM_DETAIL_DECLSPEC_safebuffers 0, 1
		#define CCM_DETAIL_DECLSPEC_selectany	0, 1
		#define CCM_DETAIL_DECLSPEC_spectre		0, 1
		#define CCM_DETAIL_DECLSPEC_thread		0, 1
		#define CCM_DETAIL_DECLSPEC_uuid		0, 1

		#ifdef _M_IX86
			#define CCM_DETAIL_DECLSPEC_naked 0, 1
		#endif

		#if _MSC_VER >= 1928
			#define CCM_DETAIL_DECLSPEC_no_sanitize_address 0, 1
		#endif

		#define CCM_DETAIL_DECLSPEC_SELECT(first, supported, ...) supported
		#define CCM_DETAIL_DECLSPEC_CHECK(args)					  CCM_DETAIL_DECLSPEC_SELECT args
		#define CCM_HAS_DECLSPEC_ATTR(x)						  CCM_DETAIL_DECLSPEC_CHECK((CCM_DETAIL_DECLSPEC_##x, 0, 0))
	#else
		#define CCM_HAS_DECLSPEC_ATTR(x) 0
	#endif
#endif
