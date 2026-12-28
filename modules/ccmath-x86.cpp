#include <ccmath/__internal/config/arch/cpu_features.hpp>

#ifdef CCMATH_RUNTIME_X86
	#include <ccmath/__internal/math/accel/scalar/sse2.hpp>
	#include <ccmath/__internal/math/accel/simd/word_ops.hpp>
	#include <ccmath/ext/batch.hpp>

namespace ccm::_internal
{
	template unsigned cpu_detail::read_xcr<0>() noexcept;

	#ifdef CCMATH_RUNTIME_FMA
	template float rt::Sse2Math<float>::fmadd(float, float, float) noexcept;
	template double rt::Sse2Math<double>::fmadd(double, double, double) noexcept;
	#endif

	#ifdef CCMATH_RUNTIME_SSE41
	template float rt::Sse2Math<float>::round_sse41<_MM_FROUND_TO_POS_INF | _MM_FROUND_NO_EXC>(float) noexcept;
	template float rt::Sse2Math<float>::round_sse41<_MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC>(float) noexcept;
	template float rt::Sse2Math<float>::round_sse41<_MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC>(float) noexcept;
	template float rt::Sse2Math<float>::round_sse41<_MM_FROUND_CUR_DIRECTION | _MM_FROUND_NO_EXC>(float) noexcept;
	template float rt::Sse2Math<float>::round_sse41<_MM_FROUND_CUR_DIRECTION>(float) noexcept;
	template double rt::Sse2Math<double>::round_sse41<_MM_FROUND_TO_POS_INF | _MM_FROUND_NO_EXC>(double) noexcept;
	template double rt::Sse2Math<double>::round_sse41<_MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC>(double) noexcept;
	template double rt::Sse2Math<double>::round_sse41<_MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC>(double) noexcept;
	template double rt::Sse2Math<double>::round_sse41<_MM_FROUND_CUR_DIRECTION | _MM_FROUND_NO_EXC>(double) noexcept;
	template double rt::Sse2Math<double>::round_sse41<_MM_FROUND_CUR_DIRECTION>(double) noexcept;
	#endif
}

	#ifdef CCMATH_HAS_SIMD_SSE2
namespace ccm::_internal::simd
{
	template bool all_zero_avx2<32>(const void *) noexcept;
	template std::size_t roots_avx2(const float *, float *, std::size_t) noexcept;
	template std::size_t roots_avx2(const double *, double *, std::size_t) noexcept;

	template std::size_t reduce_avx2<false, false>(const float *, const float *, float *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2<true, false>(const float *, const float *, float *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2<true, true>(const float *, const float *, float *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2<false, false>(const double *, const double *, double *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2<true, false>(const double *, const double *, double *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2<true, true>(const double *, const double *, double *, int *, std::size_t) noexcept;

		#if defined(CCMATH_HAS_SIMD_FMA3) || !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA)
	template std::size_t reduce_avx2_fma<false, false>(const float *, const float *, float *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2_fma<true, false>(const float *, const float *, float *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2_fma<true, true>(const float *, const float *, float *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2_fma<false, false>(const double *, const double *, double *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2_fma<true, false>(const double *, const double *, double *, int *, std::size_t) noexcept;
	template std::size_t reduce_avx2_fma<true, true>(const double *, const double *, double *, int *, std::size_t) noexcept;
		#endif
}
	#endif
#endif
