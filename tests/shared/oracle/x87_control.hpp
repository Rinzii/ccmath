// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#pragma once

#include <ccmath/__internal/predef/inline_asm.hpp>

#include <cfloat>

#if defined(CCM_HAS_X87_ASM) && LDBL_MANT_DIG == 64
	#define CCM_TEST_X87
#endif

namespace ccm::test::oracle
{
#ifdef CCM_TEST_X87
	inline unsigned short control_word()
	{
		unsigned short cw;
		CCM_INLINE_ASM("fnstcw %0" : "=m"(cw));
		return cw;
	}

	inline void set_control(unsigned short cw)
	{
		CCM_INLINE_ASM("fldcw %0" : : "m"(cw) : "memory");
	}
#endif
} // namespace ccm::test::oracle
