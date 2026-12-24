/* devctl.h - written for this environment, not from the SDP */
#ifndef QNXINC_DEVCTL_H
#define QNXINC_DEVCTL_H
#include "qnx_libc.h"
#include "sys/uio.h"
typedef struct iovec iov_t;
#define SETIOV(v, b, n) ((v)->iov_base = (void *)(b), (v)->iov_len = (n))
#ifdef __cplusplus
extern "C" {
#endif
int devctl(int, int, void *, size_t, int *);
int devctlv(int, int, int, int, const iov_t *, const iov_t *, int *);
#ifdef __cplusplus
}
#endif
#endif
