# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)

get_filename_component(include_dir "${CMAKE_CURRENT_LIST_DIR}/../../../../../include/ccmath" ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/../source.cmake")
read_header(source __internal/types/double_double.hpp)
read_header(support __internal/support/math_support.hpp)

string(FIND "${source}" "constexpr DoubleDouble split(" start)
string(FIND "${source}" "constexpr DoubleDouble exact_add(" end)
if(start LESS 0 OR end LESS_EQUAL start)
    message(FATAL_ERROR "Cannot locate the constexpr FMA implementation in double_double.hpp")
endif()
math(EXPR length "${end} - ${start}")
string(SUBSTRING "${source}" ${start} ${length} circuit)

# Keep the code pin independent of the four numeric inputs checked by Sollya.
foreach(name IN ITEMS MIN_OPERAND_EXPONENT MIN_TERM_EXPONENT MAX_EXPONENT SPLIT_SHIFT)
    if(name STREQUAL "SPLIT_SHIFT")
        set(pattern "constexpr double C = 0x1\\.0p([0-9]+) \\+ 1\\.0;")
    else()
        set(pattern "inline constexpr int EXACT_FMA_CT_${name} = (-?[0-9]+);")
    endif()
    if(NOT circuit MATCHES "${pattern}")
        message(FATAL_ERROR "Cannot read ${name} from double_double.hpp")
    endif()
    list(APPEND bounds "${CMAKE_MATCH_1}")
endforeach()

check_operations(source "rounded product" CONSECUTIVE
    "dekker_product(double a, double b)"
    "if (!support::is_constant_evaluated()) return support::fp::rounding_barrier(a*b);"
    "return a*b;")
check_operations(circuit "runtime sticky inexact"
    "constexpr unsigned check = _MM_EXCEPT_INEXACT | _MM_MASK_INEXACT;"
    "if ((_mm_getcsr() & (check | _MM_ROUND_MASK)) == check)"
    "const int ex = exact_fma_ct_exponent(x);"
    "const int ey = exact_fma_ct_exponent(y);"
    "const int ez = exact_fma_ct_exponent(z);"
    "if (exact_fma_ct_product_in_range(ex, ey) && exact_fma_ct_addend_in_range(ez)) { return fma_round_to_odd(x, y, z); }")
check_operations(circuit split "t1 = dekker_product(C, a);" "t2 = a - t1;" "hi = t1 + t2;" "return {hi, a - hi};")
check_operations(circuit dekker_mult
    "split(a)" "split(b)" "hi = dekker_product(a, b);" "(as.hi * bs.hi) - hi"
    "(as.hi * bs.lo) + t1" "(as.lo * bs.hi) + t2" "(as.lo * bs.lo) + t3")
check_operations(circuit two_sum CONSECUTIVE
    "two_sum(double a, double b) { DoubleDouble sum{};"
    "support::two_sum(sum.hi, sum.lo, a, b);"
    "return sum; }")
check_operations(support two_sum CONSECUTIVE
    "two_sum(T & s, T & t, T a, T b) {"
    "s = fp::narrow_eval(a + b);"
    "T const a_prime = fp::narrow_eval(s - b);"
    "T const b_prime = s - a_prime;"
    "T const delta_a = a - a_prime;"
    "T const delta_b = b - b_prime;"
    "t = delta_a + delta_b; }")
check_operations(circuit fma_round_to_odd "dekker_mult(x, y)" "two_sum(z, u.hi)"
    "add_round_to_odd(t.lo, u.lo)" "return t.hi + v;")
check_operations(circuit exact_fma_ct_product_in_range
    "ex >= EXACT_FMA_CT_MIN_OPERAND_EXPONENT && ex <= EXACT_FMA_CT_MAX_EXPONENT"
    "ey >= EXACT_FMA_CT_MIN_OPERAND_EXPONENT && ey <= EXACT_FMA_CT_MAX_EXPONENT"
    "ex + ey >= EXACT_FMA_CT_MIN_TERM_EXPONENT && ex + ey <= EXACT_FMA_CT_MAX_EXPONENT")
check_operations(circuit exact_fma_ct_addend_in_range
    "ez >= EXACT_FMA_CT_MIN_TERM_EXPONENT && ez <= EXACT_FMA_CT_MAX_EXPONENT")
check_operations(circuit exact_fma_ct_route
    "if (!exact_fma_ct_product_in_range(ex, ey))" "return ExactFmaCtRoute::software;"
    "exact_fma_ct_addend_in_range(ez) ? ExactFmaCtRoute::in_range : ExactFmaCtRoute::software")
check_operations(circuit exact_fma_ct_apply
    "case ExactFmaCtRoute::in_range:" "result = fma_round_to_odd(x, y, z);" "return result != 0.0;")

if(SMOKE)
    return()
endif()

find_program(sollya sollya REQUIRED)
execute_process(COMMAND "${sollya}" --noprompt --warnonstderr "${CMAKE_CURRENT_LIST_DIR}/range.sollya" --args ${bounds}
    RESULT_VARIABLE rc OUTPUT_VARIABLE verdict ERROR_VARIABLE diagnostics OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT rc STREQUAL "0" OR NOT diagnostics STREQUAL "" OR NOT verdict STREQUAL "exact_fma binary64 exponent bounds verified")
    message(FATAL_ERROR "Sollya: ${verdict}\n${diagnostics}")
endif()
message(STATUS "${verdict}")
