/* sys/resource.h - written for this environment, not from the SDP */
#ifndef QNXINC_SYS_RESOURCE_H
#define QNXINC_SYS_RESOURCE_H
#include "qnx_libc.h"
/* 64-bit limits, RLIMIT_CORE 4 (decode_runner: setrlimit) */
typedef unsigned long long rlim_t;
struct rlimit { rlim_t rlim_cur, rlim_max; };
#define RLIMIT_CORE 4
#ifdef __cplusplus
extern "C" {
#endif
int setrlimit(int, const struct rlimit *); int getrlimit(int, struct rlimit *);
#ifdef __cplusplus
}
#endif
#endif
