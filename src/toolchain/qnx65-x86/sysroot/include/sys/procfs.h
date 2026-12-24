/* sys/procfs.h - written for this environment, not from the SDP */
#ifndef QNXINC_SYS_PROCFS_H
#define QNXINC_SYS_PROCFS_H
#include "qnx_libc.h"
/* the answer of DCMD_PROC_MAPDEBUG_BASE: load address, then the path (nbt_hmi_peek) */
#define DCMD_PROC_MAPDEBUG_BASE 0x40100803
typedef struct { unsigned long long vaddr; char path[8]; } procfs_debuginfo;
#endif
