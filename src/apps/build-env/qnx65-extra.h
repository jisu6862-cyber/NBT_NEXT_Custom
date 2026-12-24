/* qnx65-extra.h - what our qnx_libc.h lacks for the myNBT apps (user 2026-12-18): record locks and sigaction, with the
   layouts and values of QNX's public lib/c/public/fcntl.h and signal.h (openqnx), for x86 little endian, 32-bit off_t.
   Given to every compile by the stand-in qcc (-include). Not checked on a car. */
#ifndef NBT_QNX65_EXTRA_H
#define NBT_QNX65_EXTRA_H
#include <qnx_libc.h>
#ifdef __cplusplus
extern "C" {
#endif

#ifndef F_SETLK
#define F_GETLK  14
#define F_SETLK  6
#define F_SETLKW 7
#define F_RDLCK  1
#define F_WRLCK  2
#define F_UNLCK  3
struct flock {
    int16_t  l_type;
    int16_t  l_whence;
    int32_t  l_zero1;
    off_t    l_start;
    off_t    l_start_hi;
    off_t    l_len;
    off_t    l_len_hi;
    pid_t    l_pid;
    uint32_t l_sysid;
};
#endif

#ifndef sa_handler
struct sigaction {
    union {
        void (*_sa_handler)(int);
        void (*_sa_sigaction)(int, void *, void *);
    } __sa_un;
    int      sa_flags;
    sigset_t sa_mask;
};
#define sa_handler   __sa_un._sa_handler
#define sa_sigaction __sa_un._sa_sigaction
int sigaction(int, const struct sigaction *, struct sigaction *) QNX_NOEXCEPT;
int sigemptyset(sigset_t *) QNX_NOEXCEPT;
int sigaddset(sigset_t *, int) QNX_NOEXCEPT;
int sigfillset(sigset_t *) QNX_NOEXCEPT;
#endif

#ifndef SPAWN_SETGROUP   /* spawn.h: QNX's own spawn() and struct inheritance (88 bytes) */
#define SPAWN_SETGROUP   0x00000001
#define SPAWN_SETSIGMASK 0x00000002
#define SPAWN_SETSIGDEF  0x00000004
#define SPAWN_SETSIGIGN  0x00000008
#define SPAWN_SETSID     0x00000200
#define SPAWN_NOZOMBIE   0x00002000
#define SPAWN_SEARCH_PATH 0x00020000
#define SPAWN_FDCLOSED   (-1)
#define SPAWN_FDOPEN     (-2)
#define SPAWN_NEWPGROUP  0
struct nbt_qnx_sched_param { int32_t sched_priority, sched_curpriority, reserved[8]; };
struct inheritance {
    unsigned long flags;
    pid_t         pgroup;
    sigset_t      sigmask, sigdefault, sigignore;
    unsigned long stack_max;
    int           policy;
    uint32_t      nd, runmask;
    struct nbt_qnx_sched_param param;
};
typedef char nbt_qnx_inheritance_size[sizeof(struct inheritance) == 88 ? 1 : -1];
pid_t spawn(const char *, int, const int[], const struct inheritance *, char * const[], char * const[]) QNX_NOEXCEPT;
pid_t spawnp(const char *, int, const int[], const struct inheritance *, char * const[], char * const[]) QNX_NOEXCEPT;
#endif

/* setjmp.h: sigsetjmp is QNX's macro over __sigjmp_prolog and _setjmp; its buffer is 13 words on x86 (our jmp_buf
   has 16) */
#ifndef sigsetjmp
typedef jmp_buf sigjmp_buf;
int _setjmp(jmp_buf) QNX_NOEXCEPT __attribute__((returns_twice));
void __sigjmp_prolog(sigjmp_buf, int) QNX_NOEXCEPT;
void siglongjmp(sigjmp_buf, int) __attribute__((noreturn));
#define sigsetjmp(env, mask) (__sigjmp_prolog((env), (mask)), _setjmp(env))
#endif
#include <devctl.h>
#ifndef PROT_EXEC
#define PROT_EXEC     0x400
#endif
#ifndef PROT_NONE
#define PROT_NONE     0x000
#endif
#ifndef SCHED_NOCHANGE
#define SCHED_NOCHANGE 0
#endif
typedef uint64_t _Uint64t;
typedef int64_t  _Int64t;
typedef uint32_t _Uint32t;
typedef int32_t  _Int32t;
typedef uint16_t _Uint16t;
typedef int16_t  _Int16t;
typedef uint8_t  _Uint8t;
typedef int8_t   _Int8t;

/* sys/statvfs.h (32-bit file offsets, little endian) */
#ifndef ST_RDONLY
#define ST_RDONLY 0x01
#define ST_NOSUID 0x04
struct statvfs {
    unsigned long f_bsize, f_frsize;
    unsigned long f_blocks, f_blocks_hi, f_bfree, f_bfree_hi, f_bavail, f_bavail_hi;
    unsigned long f_files, f_files_hi, f_ffree, f_ffree_hi, f_favail, f_favail_hi;
    unsigned long f_fsid;
    char          f_basetype[16];
    unsigned long f_flag, f_namemax, f_filler[21];
};
int statvfs(const char *, struct statvfs *) QNX_NOEXCEPT;
int fstatvfs(int, struct statvfs *) QNX_NOEXCEPT;
#endif

/* sys/procfs.h / sys/debug.h / sys/neutrino.h: a thread's status, a thread's name, the address space's maps.
   64-bit members 8-aligned, as QNX lays them out (procfs_debuginfo is 16 bytes: DCMD_PROC_MAPDEBUG_BASE) */
#ifndef DCMD_PROC_TIDSTATUS
typedef uint64_t nbt_qnx_u64 __attribute__((aligned(8)));
typedef struct {
    int si_signo, si_code, si_errno;
    int __pad[7];
} nbt_qnx_siginfo;
typedef struct _debug_thread_info {
    pid_t       pid;
    uint32_t    tid, flags;
    uint16_t    why, what;
    nbt_qnx_u64 ip, sp, stkbase, tls;
    uint32_t    stksize, tid_flags;
    uint8_t     priority, real_priority, policy, state;
    int16_t     syscall;
    uint16_t    last_cpu;
    uint32_t    timeout;
    int32_t     last_chid;
    sigset_t    sig_blocked, sig_pending;
    nbt_qnx_siginfo info;
    union { nbt_qnx_u64 filler[4]; } blocked;
    nbt_qnx_u64 start_time, sutime;
    uint8_t     extsched[8];
    nbt_qnx_u64 nsec_since_block, reserved2[4];
} procfs_status;
typedef char nbt_qnx_status_size[sizeof(procfs_status) == 224 ? 1 : -1];
typedef struct _procfs_threadctl { uint32_t tid; int32_t cmd; char data[1024]; } procfs_threadctl;
typedef struct _procfs_map_info {
    nbt_qnx_u64 vaddr, size;
    uint32_t    flags, dev;
    nbt_qnx_u64 offset, ino;
    int64_t     reserved __attribute__((aligned(8)));
} procfs_mapinfo;
typedef char nbt_qnx_mapinfo_size[sizeof(procfs_mapinfo) == 48 ? 1 : -1];
struct _thread_name { int new_name_len, name_buf_len; char name_buf[1]; };
#define _NTO_TCTL_NAME        11
#define _NTO_THREAD_NAME_MAX  100
/* devctl command: direction (to 0x80000000, from 0x40000000), size << 16, class _DCMD_PROC (8) << 8, number */
#define NBT_QNX_DCMD_PROC(dir, n, type) ((int)((dir) | ((unsigned)sizeof(type) << 16) | (8u << 8) | (n)))
#define DCMD_PROC_MAPINFO     NBT_QNX_DCMD_PROC(0x40000000u, 2, procfs_mapinfo)
#define DCMD_PROC_STATUS      NBT_QNX_DCMD_PROC(0x40000000u, 7, procfs_status)
#define DCMD_PROC_TIDSTATUS   NBT_QNX_DCMD_PROC(0xC0000000u, 7, procfs_status)
#define DCMD_PROC_THREADCTL   NBT_QNX_DCMD_PROC(0xC0000000u, 27, procfs_threadctl)
#endif

#ifdef __cplusplus
}
#endif
#endif
/* 2026-12-18 for nbt_dtc: values from QNX 6.5 io-pkt (NetBSD) */
#ifndef INADDR_NONE
#define INADDR_NONE ((unsigned int)0xffffffff)
#endif
#ifndef SO_BROADCAST
#define SO_BROADCAST 0x0020
#endif
