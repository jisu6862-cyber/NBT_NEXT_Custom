/* math.h - the car's /lib/libm.so.2 (declarations; libstdc++ <cmath> names all of them) */
#ifndef QNXINC_MATH_H
#define QNXINC_MATH_H
#ifdef __cplusplus
extern "C" {
#endif
#define HUGE_VAL __builtin_huge_val()
#define HUGE_VALF __builtin_huge_valf()
#define HUGE_VALL __builtin_huge_vall()
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define M_PI 3.14159265358979323846
#define M_PI_2 1.57079632679489661923
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4
#define MATH_ERRNO 1
#define MATH_ERREXCEPT 2
#define math_errhandling MATH_ERRNO
typedef float float_t;
typedef long double double_t;
#define QNX_M3(n) double n(double); float n##f(float); long double n##l(long double);
#define QNX_M3_2(n) double n(double, double); float n##f(float, float); long double n##l(long double, long double);
QNX_M3(acos) QNX_M3(asin) QNX_M3(atan) QNX_M3_2(atan2) QNX_M3(cos) QNX_M3(sin) QNX_M3(tan) QNX_M3(cosh) QNX_M3(sinh)
QNX_M3(tanh) QNX_M3(acosh) QNX_M3(asinh) QNX_M3(atanh) QNX_M3(exp) QNX_M3(exp2) QNX_M3(expm1) QNX_M3(log) QNX_M3(log10)
QNX_M3(log1p) QNX_M3(log2) QNX_M3(logb) QNX_M3(cbrt) QNX_M3(fabs) QNX_M3_2(hypot) QNX_M3_2(pow) QNX_M3(sqrt) QNX_M3(erf)
QNX_M3(erfc) QNX_M3(lgamma) QNX_M3(tgamma) QNX_M3(ceil) QNX_M3(floor) QNX_M3(nearbyint) QNX_M3(rint) QNX_M3(round)
QNX_M3(trunc) QNX_M3_2(fmod) QNX_M3_2(remainder) QNX_M3_2(copysign) QNX_M3_2(nextafter) QNX_M3_2(fdim) QNX_M3_2(fmax)
QNX_M3_2(fmin)
double frexp(double, int *); float frexpf(float, int *); long double frexpl(long double, int *);
double ldexp(double, int); float ldexpf(float, int); long double ldexpl(long double, int);
double modf(double, double *); float modff(float, float *); long double modfl(long double, long double *);
double scalbn(double, int); float scalbnf(float, int); long double scalbnl(long double, int);
double scalbln(double, long); float scalblnf(float, long); long double scalblnl(long double, long);
int ilogb(double); int ilogbf(float); int ilogbl(long double);
long lrint(double); long lrintf(float); long lrintl(long double);
long long llrint(double); long long llrintf(float); long long llrintl(long double);
long lround(double); long lroundf(float); long lroundl(long double);
long long llround(double); long long llroundf(float); long long llroundl(long double);
double remquo(double, double, int *); float remquof(float, float, int *); long double remquol(long double, long double, int *);
double fma(double, double, double); float fmaf(float, float, float); long double fmal(long double, long double, long double);
double nan(const char *); float nanf(const char *); long double nanl(const char *);
double nexttoward(double, long double); float nexttowardf(float, long double); long double nexttowardl(long double, long double);
#ifdef __cplusplus
}
#endif
#endif
