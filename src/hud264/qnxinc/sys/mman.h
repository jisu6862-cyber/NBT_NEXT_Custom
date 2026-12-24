/* sys/mman.h - the part cam_limit.hpp needs; values as in qnx-xgcc/src/qnx.h (proven on the car by shmtail) */
#ifndef QNXINC_SYS_MMAN_H
#define QNXINC_SYS_MMAN_H
#include "qnx_libc.h"
#ifdef __cplusplus
extern "C"
#endif
void *mmap64(void *, size_t, int, int, int, long long);
#define mmap(a, l, p, f, d, o) mmap64(a, l, p, f, d, (long long)(o))
#define PROT_READ  0x100
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)
#endif
