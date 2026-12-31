#include <ccmath/__internal/config/abi.hpp>
#include <ccmath/__internal/config/arch/cpu_features.hpp>
#include <ccmath/__internal/cpp/cstdint.hpp>

#ifdef CCMATH_RUNTIME_X86
	#include <ccmath/__internal/math/accel/scalar/sse2.hpp>
	#include <ccmath/__internal/math/accel/simd/word_ops.hpp>
	#include <ccmath/ext/batch.hpp>

CCM_BEGIN_INTERNAL_NAMESPACE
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
CCM_END_INTERNAL_NAMESPACE

	#ifdef CCMATH_HAS_SIMD_SSE2
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template bool all_zero_avx2<32>(const void *) noexcept;
		template cpp::size_t roots_avx2(const float *, float *, cpp::size_t) noexcept;
		template cpp::size_t roots_avx2(const double *, double *, cpp::size_t) noexcept;

		template cpp::size_t reduce_avx2<false, false>(const float *, const float *, float *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2<true, false>(const float *, const float *, float *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2<true, true>(const float *, const float *, float *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2<false, false>(const double *, const double *, double *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2<true, false>(const double *, const double *, double *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2<true, true>(const double *, const double *, double *, int *, cpp::size_t) noexcept;

		#if defined(CCMATH_HAS_SIMD_FMA3) || !defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA)
		template cpp::size_t reduce_avx2_fma<false, false>(const float *, const float *, float *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2_fma<true, false>(const float *, const float *, float *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2_fma<true, true>(const float *, const float *, float *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2_fma<false, false>(const double *, const double *, double *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2_fma<true, false>(const double *, const double *, double *, int *, cpp::size_t) noexcept;
		template cpp::size_t reduce_avx2_fma<true, true>(const double *, const double *, double *, int *, cpp::size_t) noexcept;
		#endif
	}

CCM_END_INTERNAL_NAMESPACE
	#endif
#endif
