#pragma once

#include "freestanding.hpp"

#ifdef CCMATH_CONFIGURED
	#if defined(CCM_CONFIG_DISABLE_RUNTIME_SIMD) != defined(CCMATH_TARGET_DISABLE_RUNTIME_SIMD)
		#error "CCM_CONFIG_DISABLE_RUNTIME_SIMD conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION) != defined(CCMATH_TARGET_ENABLE_RUNTIME_CPU_DETECTION)
		#error "CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA) != defined(CCMATH_TARGET_DISABLE_RUNTIME_BUILTIN_FMA)
		#error "CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DISABLE_INLINE_ASM) != defined(CCMATH_TARGET_DISABLE_INLINE_ASM)
		#error "CCM_CONFIG_DISABLE_INLINE_ASM conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DISABLE_ERRNO) != defined(CCMATH_TARGET_DISABLE_ERRNO)
		#error "CCM_CONFIG_DISABLE_ERRNO conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS) != defined(CCMATH_TARGET_DISABLE_PERMISSIVE_ERRNO_CONSTANTS)
		#error "CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DISABLE_FENV) != defined(CCMATH_TARGET_DISABLE_FENV)
		#error "CCM_CONFIG_DISABLE_FENV conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY) != defined(CCMATH_TARGET_ASSUME_ROUND_NEAREST_ONLY)
		#error "CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_FREESTANDING) != defined(CCMATH_TARGET_FREESTANDING)
		#error "CCM_CONFIG_FREESTANDING conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL) != defined(CCMATH_TARGET_DISABLE_REDUCED_PRECISION_POWL)
		#error "CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_NONSTANDARD_EXTENSIONS) != defined(CCMATH_TARGET_NONSTANDARD_EXTENSIONS)
		#error "CCM_CONFIG_NONSTANDARD_EXTENSIONS conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE) != defined(CCMATH_TARGET_EXIT_ON_ROUNDING_FAILURE)
		#error "CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE conflicts with the CCMath target"
	#endif
	#if defined(CCM_CONFIG_DETERMINISTIC) != defined(CCMATH_TARGET_DETERMINISTIC)
		#error "CCM_CONFIG_DETERMINISTIC conflicts with the CCMath target"
	#endif
	#if defined(CCMATH_TARGET_AVX2) && !defined(__AVX2__)
		#error "CCMath was configured for AVX2"
	#endif
	#if defined(CCMATH_TARGET_SSE2) && (defined(__AVX2__) || !(defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)))
		#error "CCMath was configured for SSE2"
	#endif
#endif

#define CCM_DETAIL_ABI_JOIN_IMPL(a, b) a##b

#define CCM_DETAIL_ABI_JOIN(a, b) CCM_DETAIL_ABI_JOIN_IMPL(a, b)

#ifdef CCM_MATH
	#include "../predef/optimization.hpp"
#endif

#ifdef CCM_CONSTEXPR_ROUNDING_MODE
	#include "fenv.hpp"
#endif

#if defined(__LDBL_MANT_DIG__)
	#define CCM_DETAIL_ABI_PRECISION __LDBL_MANT_DIG__
#elif defined(_MSC_VER)
	#define CCM_DETAIL_ABI_PRECISION 53
#endif

#ifdef CCM_DETAIL_ABI_PRECISION
	#ifdef cfg_p
		#error "cfg_p conflicts with the CCMath ABI prefix"
	#endif
	#define CCM_DETAIL_ABI_BASE cfg_p
#else
	#ifdef cfg
		#error "cfg conflicts with the CCMath ABI prefix"
	#endif
	#define CCM_DETAIL_ABI_BASE cfg

	#define CCM_DETAIL_ABI_PRECISION
#endif

#if !(defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE2))
	#define CCM_DETAIL_TAG_SSE2
#elif defined(_sse2)
	#error "_sse2 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_SSE2 _sse2
#endif

#if !(defined(__SSE4_1__) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE4_1))
	#define CCM_DETAIL_TAG_SSE41
#elif defined(_sse41)
	#error "_sse41 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_SSE41 _sse41
#endif

#if !(defined(__SSE4_2__) || defined(CCM_CONFIG_RT_SIMD_HAS_SSE4_2))
	#define CCM_DETAIL_TAG_SSE42
#elif defined(_sse42)
	#error "_sse42 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_SSE42 _sse42
#endif

#if !(defined(__AVX__))
	#define CCM_DETAIL_TAG_AVX
#elif defined(_avx)
	#error "_avx conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_AVX _avx
#endif

#if !(defined(__AVX2__) || defined(CCM_CONFIG_RT_SIMD_HAS_AVX2))
	#define CCM_DETAIL_TAG_AVX2
#elif defined(_avx2)
	#error "_avx2 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_AVX2 _avx2
#endif

#if !(defined(__FMA__) || defined(CCM_CONFIG_RT_SIMD_HAS_FMA))
	#define CCM_DETAIL_TAG_FMA
#elif defined(_fma)
	#error "_fma conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FMA _fma
#endif

#if !(defined(__FMA4__))
	#define CCM_DETAIL_TAG_FMA4
#elif defined(_fma4)
	#error "_fma4 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FMA4 _fma4
#endif

#if !(defined(__ARM_FEATURE_FMA))
	#define CCM_DETAIL_TAG_ARMFMA
#elif defined(_armfma)
	#error "_armfma conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_ARMFMA _armfma
#endif

#if !(defined(__FLT_EVAL_METHOD__) && __FLT_EVAL_METHOD__ == 1)
	#define CCM_DETAIL_TAG_EVAL64
#elif defined(_eval64)
	#error "_eval64 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_EVAL64 _eval64
#endif

#if !(defined(__FLT_EVAL_METHOD__) && (__FLT_EVAL_METHOD__ == 2 || __FLT_EVAL_METHOD__ == -1))
	#define CCM_DETAIL_TAG_EVALEXT
#elif defined(_evalext)
	#error "_evalext conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_EVALEXT _evalext
#endif

#if !(defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(CCM_CONFIG_RT_SIMD_HAS_NEON) || (defined(_M_ARM64) && !defined(_M_ARM64EC)))
	#define CCM_DETAIL_TAG_NEON
#elif defined(_neon)
	#error "_neon conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NEON _neon
#endif

#if !(defined(__FAST_MATH__) || defined(_M_FP_FAST))
	#define CCM_DETAIL_TAG_FAST
#elif defined(_fast)
	#error "_fast conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FAST _fast
#endif

#if !(defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
	#define CCM_DETAIL_TAG_FINITE
#elif defined(_finite)
	#error "_finite conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FINITE _finite
#endif

#if !(defined(__NO_MATH_ERRNO__))
	#define CCM_DETAIL_TAG_NOMATHERRNO
#elif defined(_nomatherrno)
	#error "_nomatherrno conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOMATHERRNO _nomatherrno
#endif

#if !(defined(CCM_CONFIG_RT_SIMD_HAS_SSE2) && !defined(__SSE2__) && !defined(_M_X64) && !(defined(_M_IX86_FP) && _M_IX86_FP >= 2))
	#define CCM_DETAIL_TAG_FORCEDSSE2
#elif defined(_forcedsse2)
	#error "_forcedsse2 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FORCEDSSE2 _forcedsse2
#endif

#if !(defined(CCM_CONFIG_RT_SIMD_HAS_AVX2) && !defined(__AVX2__))
	#define CCM_DETAIL_TAG_FORCEDAVX2
#elif defined(_forcedavx2)
	#error "_forcedavx2 conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FORCEDAVX2 _forcedavx2
#endif

#if !(defined(CCM_CONFIG_RT_SIMD_HAS_FMA) && !defined(__FMA__))
	#define CCM_DETAIL_TAG_FORCEDFMA
#elif defined(_forcedfma)
	#error "_forcedfma conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FORCEDFMA _forcedfma
#endif

#if !(defined(CCM_CONFIG_RT_SIMD_HAS_NEON) && !defined(__ARM_NEON) && !defined(__ARM_NEON__) && !defined(_M_ARM64))
	#define CCM_DETAIL_TAG_FORCEDNEON
#elif defined(_forcedneon)
	#error "_forcedneon conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FORCEDNEON _forcedneon
#endif

#if !(defined(CCM_CONFIG_FORCE_FENV_H) && !defined(CCM_CONFIG_DISABLE_FENV))
	#define CCM_DETAIL_TAG_CFENVH
#elif defined(_cfenvh)
	#error "_cfenvh conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_CFENVH _cfenvh
#endif

#if !(defined(CCM_CONFIG_NO_FORCED_INLINE))
	#define CCM_DETAIL_TAG_NOFORCEINLINE
#elif defined(_noforceinline)
	#error "_noforceinline conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOFORCEINLINE _noforceinline
#endif

#if !(defined(CCM_MATH_HAS_NO_ERRNO) && !defined(CCM_CONFIG_DISABLE_ERRNO))
	#define CCM_DETAIL_TAG_MATHNOERRNO
#elif defined(_mathnoerrno)
	#error "_mathnoerrno conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_MATHNOERRNO _mathnoerrno
#endif

#if !(defined(CCM_MATH_HAS_NO_EXCEPT) && !defined(CCM_CONFIG_DISABLE_FENV))
	#define CCM_DETAIL_TAG_MATHNOEXCEPT
#elif defined(_mathnoexcept)
	#error "_mathnoexcept conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_MATHNOEXCEPT _mathnoexcept
#endif

#if !(defined(CCM_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY) && !defined(CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY))
	#define CCM_DETAIL_TAG_MATHNEAREST
#elif defined(_mathnearest)
	#error "_mathnearest conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_MATHNEAREST _mathnearest
#endif

#if !(defined(CCM_DETAIL_ROUNDING_MODE) && CCM_DETAIL_ROUNDING_MODE == CCM_FE_UPWARD)
	#define CCM_DETAIL_TAG_RUP
#elif defined(_rup)
	#error "_rup conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_RUP _rup
#endif

#if !(defined(CCM_DETAIL_ROUNDING_MODE) && CCM_DETAIL_ROUNDING_MODE == CCM_FE_DOWNWARD)
	#define CCM_DETAIL_TAG_RDOWN
#elif defined(_rdown)
	#error "_rdown conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_RDOWN _rdown
#endif

#if !(defined(CCM_DETAIL_ROUNDING_MODE) && CCM_DETAIL_ROUNDING_MODE == CCM_FE_TOWARDZERO)
	#define CCM_DETAIL_TAG_RZERO
#elif defined(_rzero)
	#error "_rzero conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_RZERO _rzero
#endif

#if !(defined(CCM_CONFIG_DETERMINISTIC))
	#define CCM_DETAIL_TAG_DET
#elif defined(_det)
	#error "_det conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_DET _det
#endif

#if !(defined(CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION))
	#define CCM_DETAIL_TAG_DISPATCH
#elif defined(_dispatch)
	#error "_dispatch conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_DISPATCH _dispatch
#endif

#if !(defined(CCM_CONFIG_NONSTANDARD_EXTENSIONS))
	#define CCM_DETAIL_TAG_EXTENSIONS
#elif defined(_extensions)
	#error "_extensions conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_EXTENSIONS _extensions
#endif

#if !(defined(CCM_CONFIG_FREESTANDING))
	#define CCM_DETAIL_TAG_FREE
#elif defined(_free)
	#error "_free conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_FREE _free
#endif

#if !(defined(CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY))
	#define CCM_DETAIL_TAG_NEAREST
#elif defined(_nearest)
	#error "_nearest conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NEAREST _nearest
#endif

#if !(defined(CCM_CONFIG_DISABLE_INLINE_ASM))
	#define CCM_DETAIL_TAG_NOASM
#elif defined(_noasm)
	#error "_noasm conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOASM _noasm
#endif

#if !(defined(CCM_CONFIG_DISABLE_ERRNO))
	#define CCM_DETAIL_TAG_NOERRNO
#elif defined(_noerrno)
	#error "_noerrno conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOERRNO _noerrno
#endif

#if !(defined(CCM_CONFIG_DISABLE_FENV))
	#define CCM_DETAIL_TAG_NOFENV
#elif defined(_nofenv)
	#error "_nofenv conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOFENV _nofenv
#endif

#if !(defined(CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA))
	#define CCM_DETAIL_TAG_NOFMA
#elif defined(_nofma)
	#error "_nofma conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOFMA _nofma
#endif

#if !(defined(CCM_CONFIG_DISABLE_RUNTIME_SIMD))
	#define CCM_DETAIL_TAG_NOSIMD
#elif defined(_nosimd)
	#error "_nosimd conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_NOSIMD _nosimd
#endif

#if !(defined(CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE))
	#define CCM_DETAIL_TAG_STRICT
#elif defined(_strict)
	#error "_strict conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_STRICT _strict
#endif

#if !(defined(CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS))
	#define CCM_DETAIL_TAG_STRICTERRNO
#elif defined(_stricterrno)
	#error "_stricterrno conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_STRICTERRNO _stricterrno
#endif

#if !(defined(CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL))
	#define CCM_DETAIL_TAG_WIDEPOW
#elif defined(_widepow)
	#error "_widepow conflicts with the CCMath ABI tag"
#else
	#define CCM_DETAIL_TAG_WIDEPOW _widepow
#endif

#define CCM_DETAIL_PASTE_IMPL(base_,                                                                                                                           \
							  precision_,                                                                                                                      \
							  tag_sse2,                                                                                                                        \
							  tag_sse41,                                                                                                                       \
							  tag_sse42,                                                                                                                       \
							  tag_avx,                                                                                                                         \
							  tag_avx2,                                                                                                                        \
							  tag_fma,                                                                                                                         \
							  tag_fma4,                                                                                                                        \
							  tag_armfma,                                                                                                                      \
							  tag_eval64,                                                                                                                      \
							  tag_evalext,                                                                                                                     \
							  tag_neon,                                                                                                                        \
							  tag_fast,                                                                                                                        \
							  tag_finite,                                                                                                                      \
							  tag_nomatherrno,                                                                                                                 \
							  tag_forcedsse2,                                                                                                                  \
							  tag_forcedavx2,                                                                                                                  \
							  tag_forcedfma,                                                                                                                   \
							  tag_forcedneon,                                                                                                                  \
							  tag_cfenvh,                                                                                                                      \
							  tag_noforceinline,                                                                                                               \
							  tag_mathnoerrno,                                                                                                                 \
							  tag_mathnoexcept,                                                                                                                \
							  tag_mathnearest,                                                                                                                 \
							  tag_rup,                                                                                                                         \
							  tag_rdown,                                                                                                                       \
							  tag_rzero,                                                                                                                       \
							  tag_det,                                                                                                                         \
							  tag_dispatch,                                                                                                                    \
							  tag_extensions,                                                                                                                  \
							  tag_free,                                                                                                                        \
							  tag_nearest,                                                                                                                     \
							  tag_noasm,                                                                                                                       \
							  tag_noerrno,                                                                                                                     \
							  tag_nofenv,                                                                                                                      \
							  tag_nofma,                                                                                                                       \
							  tag_nosimd,                                                                                                                      \
							  tag_strict,                                                                                                                      \
							  tag_stricterrno,                                                                                                                 \
							  tag_widepow)                                                                                                                     \
	base_ ## precision_ ## tag_sse2 ## tag_sse41 ## tag_sse42 ## tag_avx ## tag_avx2 ## tag_fma ## tag_fma4 ## tag_armfma ## tag_eval64 ## tag_evalext ## tag_neon ## tag_fast ## tag_finite ## tag_nomatherrno ## tag_forcedsse2 ## tag_forcedavx2 ## tag_forcedfma ## tag_forcedneon ## tag_cfenvh ## tag_noforceinline ## tag_mathnoerrno ## tag_mathnoexcept ## tag_mathnearest ## tag_rup ## tag_rdown ## tag_rzero ## tag_det ## tag_dispatch ## tag_extensions ## tag_free ## tag_nearest ## tag_noasm ## tag_noerrno ## tag_nofenv ## tag_nofma ## tag_nosimd ## tag_strict ## tag_stricterrno ## tag_widepow

#define CCM_DETAIL_ABI_RESCAN(tokens) tokens

#define CCM_DETAIL_PASTE(tags) CCM_DETAIL_ABI_RESCAN(CCM_DETAIL_PASTE_IMPL tags)

#define CCMATH_CONFIG_NAMESPACE                                                                                                                                \
	CCM_DETAIL_PASTE((CCM_DETAIL_ABI_BASE,                                                                                                                     \
					  CCM_DETAIL_ABI_PRECISION,                                                                                                                \
					  CCM_DETAIL_TAG_SSE2,                                                                                                                     \
					  CCM_DETAIL_TAG_SSE41,                                                                                                                    \
					  CCM_DETAIL_TAG_SSE42,                                                                                                                    \
					  CCM_DETAIL_TAG_AVX,                                                                                                                      \
					  CCM_DETAIL_TAG_AVX2,                                                                                                                     \
					  CCM_DETAIL_TAG_FMA,                                                                                                                      \
					  CCM_DETAIL_TAG_FMA4,                                                                                                                     \
					  CCM_DETAIL_TAG_ARMFMA,                                                                                                                   \
					  CCM_DETAIL_TAG_EVAL64,                                                                                                                   \
					  CCM_DETAIL_TAG_EVALEXT,                                                                                                                  \
					  CCM_DETAIL_TAG_NEON,                                                                                                                     \
					  CCM_DETAIL_TAG_FAST,                                                                                                                     \
					  CCM_DETAIL_TAG_FINITE,                                                                                                                   \
					  CCM_DETAIL_TAG_NOMATHERRNO,                                                                                                              \
					  CCM_DETAIL_TAG_FORCEDSSE2,                                                                                                               \
					  CCM_DETAIL_TAG_FORCEDAVX2,                                                                                                               \
					  CCM_DETAIL_TAG_FORCEDFMA,                                                                                                                \
					  CCM_DETAIL_TAG_FORCEDNEON,                                                                                                               \
					  CCM_DETAIL_TAG_CFENVH,                                                                                                                   \
					  CCM_DETAIL_TAG_NOFORCEINLINE,                                                                                                            \
					  CCM_DETAIL_TAG_MATHNOERRNO,                                                                                                              \
					  CCM_DETAIL_TAG_MATHNOEXCEPT,                                                                                                             \
					  CCM_DETAIL_TAG_MATHNEAREST,                                                                                                              \
					  CCM_DETAIL_TAG_RUP,                                                                                                                      \
					  CCM_DETAIL_TAG_RDOWN,                                                                                                                    \
					  CCM_DETAIL_TAG_RZERO,                                                                                                                    \
					  CCM_DETAIL_TAG_DET,                                                                                                                      \
					  CCM_DETAIL_TAG_DISPATCH,                                                                                                                 \
					  CCM_DETAIL_TAG_EXTENSIONS,                                                                                                               \
					  CCM_DETAIL_TAG_FREE,                                                                                                                     \
					  CCM_DETAIL_TAG_NEAREST,                                                                                                                  \
					  CCM_DETAIL_TAG_NOASM,                                                                                                                    \
					  CCM_DETAIL_TAG_NOERRNO,                                                                                                                  \
					  CCM_DETAIL_TAG_NOFENV,                                                                                                                   \
					  CCM_DETAIL_TAG_NOFMA,                                                                                                                    \
					  CCM_DETAIL_TAG_NOSIMD,                                                                                                                   \
					  CCM_DETAIL_TAG_STRICT,                                                                                                                   \
					  CCM_DETAIL_TAG_STRICTERRNO,                                                                                                              \
					  CCM_DETAIL_TAG_WIDEPOW))
