/* sys/pathmgr.h - written for this environment, not from the SDP */
#ifndef QNXINC_SYS_PATHMGR_H
#define QNXINC_SYS_PATHMGR_H
#include "qnx_libc.h"
#ifdef __cplusplus
extern "C" {
#endif
int pathmgr_symlink(const char *, const char *); int pathmgr_unlink(const char *);
#ifdef __cplusplus
}
#endif
#endif
