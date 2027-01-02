#pragma once

#include <float.h>

#ifdef __cplusplus
extern "C" {
#endif

float cr_expf(float);
double cr_exp(double);
float cr_exp2f(float);
double cr_exp2(double);
float cr_expm1f(float);
double cr_expm1(double);
float cr_logf(float);
double cr_log(double);
float cr_log2f(float);
double cr_log2(double);
float cr_log10f(float);
double cr_log10(double);
float cr_log1pf(float);
double cr_log1p(double);
float cr_sinf(float);
double cr_sin(double);
float cr_cosf(float);
double cr_cos(double);
float cr_tanf(float);
double cr_tan(double);
float cr_asinf(float);
double cr_asin(double);
float cr_acosf(float);
double cr_acos(double);
float cr_atanf(float);
double cr_atan(double);
float cr_cbrtf(float);
double cr_cbrt(double);
float cr_powf(float, float);
double cr_pow(double, double);
float cr_atan2f(float, float);
double cr_atan2(double, double);
float cr_hypotf(float, float);
double cr_hypot(double, double);

#if LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384
long double cr_powl(long double, long double);
#endif

#ifdef __cplusplus
}
#endif
