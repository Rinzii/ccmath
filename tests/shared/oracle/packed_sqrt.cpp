// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <ccmath/ext/batch.hpp>

#include <cstddef>

// Per-function targets can differ from the compiler command line.
#ifdef CCMATH_AUDIT_ROOTS
	#if defined(CCMATH_HAS_SIMD_AVX2) || (defined(CCMATH_HAS_SIMD_SSE2) && defined(CCMATH_RUNTIME_X86))
		#pragma message("CCM_ROOTS_AVX2")
	#elif defined(CCMATH_HAS_SIMD_SSE2)
		#pragma message("CCM_ROOTS_SSE2")
	#elif defined(CCMATH_HAS_SIMD_NEON64)
		#pragma message("CCM_ROOTS_NEON64")
	#else
		#pragma message("CCM_ROOTS_SCALAR")
	#endif
#endif

namespace independent
{
	template <typename T>
	void packed_roots(T * dst, const T * src, std::size_t count)
	{
		ccm::ext::batch::sqrt(src, dst, count);
	}

	template void packed_roots(float *, const float *, std::size_t);
	template void packed_roots(double *, const double *, std::size_t);
	template void packed_roots(long double *, const long double *, std::size_t);
} // namespace independent
