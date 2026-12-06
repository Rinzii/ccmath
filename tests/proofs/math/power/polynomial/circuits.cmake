# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Match the polynomial evaluation order in the headers.
function(circuit header fragment)
    string(REGEX REPLACE "[ \r\t\n]+" "" code "${${header}}")
    string(REGEX REPLACE "[ \r\t\n]+" "" expected "${fragment}")
    string(FIND "${code}" "${expected}" match)
    if(match EQUAL -1)
        message(FATAL_ERROR "Review the ${header} polynomial certificate: source changed at\n${fragment}")
    endif()
endfunction()

circuit(pow [=[
    const double lo6_sqr = lo6 * lo6;
    const double d0 = support::multiply_add(lo6, POW_EXP2_COEFFS[2], POW_EXP2_COEFFS[1]);
    const double d1 = support::multiply_add(lo6, POW_EXP2_COEFFS[4], POW_EXP2_COEFFS[3]);
    const double pp = support::polyeval(lo6_sqr, d0, d1, POW_EXP2_COEFFS[5]);
]=])
circuit(powf [=[
    const double lo6_sqr = lo6 * lo6;
    const double d0 = support::multiply_add(lo6, EXP2_COEFFS[1], EXP2_COEFFS[0]);
    const double d1 = support::multiply_add(lo6, EXP2_COEFFS[3], EXP2_COEFFS[2]);
    const double d2 = support::multiply_add(lo6, EXP2_COEFFS[5], EXP2_COEFFS[4]);
    const double pp = ::ccm::_internal::support::polyeval(lo6_sqr, d0, d1, d2);
]=])
circuit(pow [=[
    const double dx2 = dx * dx;
    const double c0 = support::multiply_add(dx, POW_LOG2_COEFFS[2], POW_LOG2_COEFFS[1]);
    const double c1 = support::multiply_add(dx, POW_LOG2_COEFFS[4], POW_LOG2_COEFFS[3]);
    const double c2 = support::multiply_add(dx, POW_LOG2_COEFFS[6], POW_LOG2_COEFFS[5]);
    const double p = support::polyeval(dx2, c0, c1, c2);
]=])
circuit(powf [=[
    const double dx2 = dx * dx;
    const double c0 = support::multiply_add(dx, COEFFS[1], COEFFS[0]);
    const double c1 = support::multiply_add(dx, COEFFS[3], COEFFS[2]);
    const double c2 = support::multiply_add(dx, COEFFS[5], COEFFS[4]);
    const double p = ::ccm::_internal::support::polyeval(dx2, c0, c1, c2);
]=])
circuit(pow [=[
    support::polyeval(dx2, POW_DD_LOG2P_COEFFS[0], POW_DD_LOG2P_COEFFS[1], POW_DD_LOG2P_COEFFS[2],
                      POW_DD_LOG2P_COEFFS[3], POW_DD_LOG2P_COEFFS[4], POW_DD_LOG2P_COEFFS[5]);
]=])
circuit(pow [=[
    support::polyeval(lo6, POW_DD_EXP2_COEFFS[0], POW_DD_EXP2_COEFFS[1], POW_DD_EXP2_COEFFS[2], POW_DD_EXP2_COEFFS[3],
                      POW_DD_EXP2_COEFFS[4], POW_DD_EXP2_COEFFS[5], POW_DD_EXP2_COEFFS[6], POW_DD_EXP2_COEFFS[7],
                      POW_DD_EXP2_COEFFS[8], POW_DD_EXP2_COEFFS[9]);
]=])
