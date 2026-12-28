# Declarative rigorous oracle registry.

if (CCMATH_ENABLE_MPFR_TESTS AND TARGET ccmath::mpfr_oracle)
    ccmath_oracle_target(mpfr mpfr-references references_test.cpp)
    ccmath_oracle_test(mpfr-references TIMEOUT 60)

    ccmath_oracle_target(mpfr mpfr-reductions mpfr_reductions.cpp)
    ccmath_oracle_test(mpfr-reductions TIMEOUT 180)

    # Only the MPFR driver needs strict rounding. Compile the loops with the consumer's options.
    ccmath_oracle_target(mpfr mpfr-user-loops mpfr_user_loops.cpp)
    foreach (side IN ITEMS independent native)
        add_library(ccmath-loops-${side} OBJECT ../shared/oracle/user_loops.cpp)
        target_link_libraries(ccmath-loops-${side} PRIVATE ccmath-test-headers)
        target_link_libraries(ccmath-rigorous-mpfr-user-loops PRIVATE ccmath-loops-${side})
    endforeach ()
    target_compile_definitions(ccmath-loops-native PRIVATE CCMATH_COMPARE_NATIVE)
    ccmath_oracle_test(mpfr-user-loops TIMEOUT 180)

    ccmath_oracle_target(mpfr mpfr-sqrt-extended mpfr_sqrt_extended.cpp)
    ccmath_oracle_test(mpfr-sqrt-extended TIMEOUT 180)

    ccmath_oracle_target(mpfr mpfr-packed-sqrt mpfr_packed_sqrt.cpp)
    add_library(ccmath-packed-sqrt OBJECT ../shared/oracle/packed_sqrt.cpp)
    target_link_libraries(ccmath-packed-sqrt PRIVATE ccmath-test-headers)
    target_link_libraries(ccmath-rigorous-mpfr-packed-sqrt PRIVATE ccmath-packed-sqrt)
    ccmath_oracle_test(mpfr-packed-sqrt TIMEOUT 180)

    ccmath_oracle_target(mpfr mpfr-packed-remainders mpfr_packed_remainders.cpp)
    add_library(ccmath-packed-remainders OBJECT ../shared/oracle/packed_remainders.cpp)
    target_link_libraries(ccmath-packed-remainders PRIVATE ccmath-test-headers)
    target_link_libraries(ccmath-rigorous-mpfr-packed-remainders PRIVATE ccmath-packed-remainders)
    ccmath_oracle_test(mpfr-packed-remainders TIMEOUT 180)

    ccmath_oracle_target(mpfr mpfr-tangent mpfr_tangent.cpp)
    ccmath_oracle_test(mpfr-tangent TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-atan mpfr_atan.cpp)
    ccmath_oracle_test(mpfr-atan TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-erf mpfr_erf.cpp)
    ccmath_oracle_test(mpfr-erf TIMEOUT 300)

    ccmath_oracle_target(mpfr mpfr-sincos mpfr_sincos.cpp)
    ccmath_oracle_test(mpfr-sincos TIMEOUT 240)

    ccmath_oracle_target(mpfr mpfr-asin mpfr_asin.cpp)
    ccmath_oracle_test(mpfr-asin TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-small-correction mpfr_small_correction.cpp)
    ccmath_oracle_test(mpfr-small-correction TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-small-powers mpfr_small_powers.cpp)
    ccmath_oracle_test(mpfr-small-powers TIMEOUT 300)

    ccmath_oracle_target(mpfr mpfr-public mpfr_public.cpp)
    ccmath_oracle_test(mpfr-public TIMEOUT 300)

    ccmath_oracle_target(mpfr mpfr-logaddexp mpfr_logaddexp.cpp)
    ccmath_oracle_test(mpfr-logaddexp TIMEOUT 120)

    ccmath_oracle_target(mpfr mpfr-big-int big_int_gmp.cpp)
    ccmath_oracle_test(mpfr-big-int TIMEOUT 180 WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

    ccmath_oracle_target(mpfr mpfr-pow mpfr_pow_double.cpp)
    ccmath_oracle_test(mpfr-pow TIMEOUT 600
            --mode=quick --path=public_default --log-output=mpfr-pow-double-public_default.json)
    ccmath_oracle_test(mpfr-pow-generic TARGET mpfr-pow TIMEOUT 600
            --mode=quick --path=generic_runtime,generic_modeled_domain --log-output=mpfr-pow-double-generic.json)

    ccmath_oracle_target(mpfr mpfr-powf mpfr_pow_float.cpp)
    ccmath_oracle_test(mpfr-powf TIMEOUT 900
            --mode=quick --path=public_default --log-output=mpfr-powf-public_default.json)
    ccmath_oracle_test(mpfr-powf-reduced TARGET mpfr-powf TIMEOUT 900
            --mode=quick --path=public_default --domain=mantissa-sweep,subnormal-x --log-output=mpfr-powf-reduced-domains.json)
    ccmath_oracle_test(mpfr-powf-generic TARGET mpfr-powf TIMEOUT 900
            --mode=quick --path=generic_runtime,generic_modeled_domain --log-output=mpfr-powf-generic.json)

    ccmath_oracle_target(mpfr mpfr-common-fma mpfr_common_fma.cpp)
    ccmath_oracle_test(mpfr-common-fma TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-hypot mpfr_hypot.cpp)
    ccmath_oracle_test(mpfr-hypot TIMEOUT 240)
    ccmath_oracle_target(mpfr mpfr-rounding mpfr_rounding.cpp)
    ccmath_oracle_test(mpfr-rounding TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-exact-fma mpfr_exact_fma.cpp)
    ccmath_oracle_test(mpfr-exact-fma TIMEOUT 180)
    ccmath_oracle_target(mpfr mpfr-fma mpfr_fma_double.cpp)
    ccmath_oracle_target(mpfr mpfr-fmaf mpfr_fma_float.cpp)
    set(fma_args --mode=quick --path=public_default,software_fallback,quiet_generic --rounding-modes=all)
    ccmath_oracle_test(mpfr-fma TIMEOUT 600 ${fma_args} --log-output=mpfr-fma-double.json)
    ccmath_oracle_test(mpfr-fmaf TIMEOUT 600 ${fma_args} --log-output=mpfr-fmaf.json)

    ccmath_oracle_target(mpfr mpfr-powl mpfr_powl.cpp)
    ccmath_oracle_test(mpfr-powl TIMEOUT 300 --mode=quick --json-output=mpfr-powl.json)
    ccmath_oracle_target(mpfr mpfr-extended mpfr_extended.cpp)
    ccmath_oracle_test(mpfr-extended TIMEOUT 300)
    set_tests_properties(ccmath-rigorous-mpfr-extended PROPERTIES SKIP_RETURN_CODE 77)
    ccmath_oracle_target(mpfr powl-characterization powl_platform_characterization.cpp)
    ccmath_oracle_test(powl-characterization TIMEOUT 120 --json-output=powl-platform.json)

    ccmath_oracle_target(mpfr pow-search pow_adversarial_search.cpp)
    if (CCMATH_ENABLE_SEARCH_TOOLS)
        ccmath_oracle_test(pow-search-smoke TARGET pow-search TIMEOUT 60
                --mode=near-one --count=256 --path=public_default)
    endif ()

    ccmath_oracle_target(mpfr cross-libm-pow cross_libm_pow.cpp)
    if (CCMATH_ENABLE_CROSS_LIBM_TESTS)
        ccmath_oracle_test(cross-libm-pow-smoke TARGET cross-libm-pow TIMEOUT 60
                --corpus=quick --format=json --output=cross-libm-pow-quick.json)
    endif ()

    ccmath_oracle_target(mpfr mpfr-unary mpfr_unary.cpp)

    # Sampled, CI-friendly smoke per unary function. The doc-quality numbers (large sampled binary64
    # and exhaustive binary32) come from tools/measure_ulp.sh, not from these ctests, so these stay
    # bounded and do not write the canonical summary JSON the doc generator consumes.
    set(double_functions exp exp2 expm1 log log1p log2 log10 sin cos tan asin acos atan cbrt sqrt tgamma lgamma)
    set(float_functions exp log sin cos tan sqrt tgamma lgamma)
    foreach (precision IN ITEMS double float)
        foreach (fn IN LISTS ${precision}_functions)
            ccmath_oracle_test(mpfr-unary-${fn}-${precision} TARGET mpfr-unary TIMEOUT 300
                    --function=${fn} --type=${precision} --mode=quick --count=20000 --rounding-modes=all)
        endforeach ()
    endforeach ()
endif ()

if (CCMATH_ENABLE_COREMATH_TESTS AND TARGET ccmath::coremath_oracle)
    ccmath_oracle_target(coremath coremath-pow coremath_pow_double.cpp)
    ccmath_oracle_target(coremath coremath-powf coremath_pow_float.cpp)
    set(coremath_args --mode=quick --path=generic_runtime --rounding-modes=all)
    ccmath_oracle_test(coremath-pow TIMEOUT 900 ${coremath_args} --log-output=coremath-pow-double-generic_runtime.json)
    ccmath_oracle_test(coremath-powf TIMEOUT 1200 ${coremath_args} --log-output=coremath-powf-generic_runtime.json)
    ccmath_oracle_test(coremath-powf-reduced TARGET coremath-powf TIMEOUT 1200
            ${coremath_args} --domain=mantissa-sweep,subnormal-x --log-output=coremath-powf-reduced-domains.json)
endif ()
