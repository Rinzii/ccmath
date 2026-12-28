#pragma once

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

#if defined(_MSC_VER) && defined(_WIN32)
	#ifdef CCM_CONFIG_DISABLE_RUNTIME_SIMD
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_RUNTIME_SIMD", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_RUNTIME_SIMD", "0")
	#endif
	#ifdef CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION
		#pragma detect_mismatch("CCMath.CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION", "0")
	#endif
	#ifdef CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_RUNTIME_BUILTIN_FMA", "0")
	#endif
	#ifdef CCM_CONFIG_DISABLE_INLINE_ASM
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_INLINE_ASM", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_INLINE_ASM", "0")
	#endif
	#ifdef CCM_CONFIG_DISABLE_ERRNO
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_ERRNO", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_ERRNO", "0")
	#endif
	#ifdef CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_PERMISSIVE_ERRNO_CONSTANTS", "0")
	#endif
	#ifdef CCM_CONFIG_DISABLE_FENV
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_FENV", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_FENV", "0")
	#endif
	#ifdef CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY
		#pragma detect_mismatch("CCMath.CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_ASSUME_ROUND_NEAREST_ONLY", "0")
	#endif
	#ifdef CCM_CONFIG_FREESTANDING
		#pragma detect_mismatch("CCMath.CCM_CONFIG_FREESTANDING", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_FREESTANDING", "0")
	#endif
	#ifdef CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL", "0")
	#endif
	#ifdef CCM_CONFIG_NONSTANDARD_EXTENSIONS
		#pragma detect_mismatch("CCMath.CCM_CONFIG_NONSTANDARD_EXTENSIONS", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_NONSTANDARD_EXTENSIONS", "0")
	#endif
	#ifdef CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE
		#pragma detect_mismatch("CCMath.CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_EXIT_ON_ROUNDING_FAILURE", "0")
	#endif
	#ifdef CCM_CONFIG_DETERMINISTIC
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DETERMINISTIC", "1")
	#else
		#pragma detect_mismatch("CCMath.CCM_CONFIG_DETERMINISTIC", "0")
	#endif
	#ifdef __SSE2__
		#pragma detect_mismatch("CCMath.__SSE2__", "1")
	#else
		#pragma detect_mismatch("CCMath.__SSE2__", "0")
	#endif
	#ifdef __SSE4_1__
		#pragma detect_mismatch("CCMath.__SSE4_1__", "1")
	#else
		#pragma detect_mismatch("CCMath.__SSE4_1__", "0")
	#endif
	#ifdef __AVX__
		#pragma detect_mismatch("CCMath.__AVX__", "1")
	#else
		#pragma detect_mismatch("CCMath.__AVX__", "0")
	#endif
	#ifdef __AVX2__
		#pragma detect_mismatch("CCMath.__AVX2__", "1")
	#else
		#pragma detect_mismatch("CCMath.__AVX2__", "0")
	#endif
	#ifdef __FMA__
		#pragma detect_mismatch("CCMath.__FMA__", "1")
	#else
		#pragma detect_mismatch("CCMath.__FMA__", "0")
	#endif
	#ifdef __ARM_NEON
		#pragma detect_mismatch("CCMath.__ARM_NEON", "1")
	#else
		#pragma detect_mismatch("CCMath.__ARM_NEON", "0")
	#endif
#endif
