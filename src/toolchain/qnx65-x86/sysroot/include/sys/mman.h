/* sys/mman.h - written for this environment; PROT_* and MAP_SHARED as seen in libnbt_a2i_shim.so */
#ifndef QNXINC_SYS_MMAN_H
#define QNXINC_SYS_MMAN_H
#include "qnx_libc.h"
#ifdef __cplusplus
extern "C" {
#endif
void *mmap64(void *, size_t, int, int, int, long long);
int munmap(void *, size_t);
int shm_open(const char *, int, mode_t);
int shm_unlink(const char *);
#ifdef __cplusplus
}
#endif
#define mmap(a, l, p, f, d, o) mmap64(a, l, p, f, d, (long long)(o))
#define PROT_READ  0x100
#define PROT_WRITE 0x200
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)
#endif