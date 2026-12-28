// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#pragma once

#include <cfloat>

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER) && (defined(__GNUC__) || defined(__clang__)) && LDBL_MANT_DIG == 64
	#define CCM_TEST_X87
#endif

namespace ccm::test::oracle
{
#ifdef CCM_TEST_X87
	inline unsigned short control_word()
	{
		unsigned short cw;
		__asm__ volatile("fnstcw %0" : "=m"(cw));
		return cw;
	}

	inline void set_control(unsigned short cw)
	{
		__asm__ volatile("fldcw %0" : : "m"(cw) : "memory");
	}
#endif
} // namespace ccm::test::oracle
