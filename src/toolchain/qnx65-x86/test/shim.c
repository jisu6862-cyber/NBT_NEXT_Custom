/* shim.c - a stand-in for the car's libc.so.3, only to RUN our QNX programs on the build PC: QNX names, constants and
   structure sizes on top of glibc. It tests the compiler, start code and C++ library, not QNX itself. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#define R(n) ({ static void *p; if (!p) p = dlsym(RTLD_NEXT, #n); (__typeof__(&n))p; })
typedef void (*fn)(void);
char _Stdin[80], _Stdout[80], _Stderr[80];
static FILE *F(void *f) { return f == _Stdin ? stdin : f == _Stdout ? stdout : f == _Stderr ? stderr : f; }
void _init_libc(int c, char **v, char **e, void *a, fn x) { (void)c; (void)v; (void)e; (void)a; (void)x; }
void _preinit_array(fn *a, fn *b) { for (; a < b; ++a) (*a)(); }
void _init_array(fn *a, fn *b) { for (; a < b; ++a) (*a)(); }
static fn *fa, *fb; static void fini(void) { while (fb > fa) (*--fb)(); }
void _fini_array(fn *a, fn *b) { fa = a; fb = b; atexit(fini); }
int *__get_errno_ptr(void) { return &errno; }
size_t fwrite(const void *p, size_t s, size_t n, FILE *f) { return R(fwrite)(p, s, n, F(f)); }
int fputs(const char *s, FILE *f) { return R(fputs)(s, F(f)); }
int fflush(FILE *f) { return R(fflush)(f ? F(f) : 0); }
int putc(int c, FILE *f) { return fputc(c, F(f)); }
int fileno(FILE *f) { return R(fileno)(F(f)); }
int vfprintf(FILE *f, const char *m, va_list a) { return R(vfprintf)(F(f), m, a); }
int fprintf(FILE *f, const char *m, ...) { va_list a; va_start(a, m); int r = R(vfprintf)(F(f), m, a); va_end(a); return r; }
static int oflags(int q) { return (q & 0x80 ? O_NONBLOCK : 0) | (q & 0x400 ? O_EXCL : 0) | (q & 3) | (q & 0x100 ? O_CREAT : 0) | (q & 0x200 ? O_TRUNC : 0) | (q & 8 ? O_APPEND : 0); }
int acp_fd(void);
int open(const char *p, int q, ...) { if (!strncmp(p, "/dev/i2c/", 9)) return acp_fd(); va_list a; va_start(a, q); int m = va_arg(a, int); va_end(a); return ((int (*)(const char *, int, ...))R(open))(p, oflags(q), m); }
/* QNX sync objects are 8 bytes: keep a pointer to the glibc one there */
static pthread_mutex_t *M(void *m) { return *(pthread_mutex_t **)m; }
static void lazy(void *, int);
static pthread_cond_t *C(void *m) { lazy(m, 1); return *(pthread_cond_t **)m; }
int pthread_mutexattr_init(pthread_mutexattr_t *a) { *(int *)a = 0; return 0; }
int pthread_mutexattr_settype(pthread_mutexattr_t *a, int t) { *(int *)a = t; return 0; }
int pthread_mutexattr_destroy(pthread_mutexattr_t *a) { (void)a; return 0; }
int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a) {
    pthread_mutexattr_t x; R(pthread_mutexattr_init)(&x);
    R(pthread_mutexattr_settype)(&x, a && *(const int *)a == 2 ? PTHREAD_MUTEX_RECURSIVE : PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_t *r = malloc(sizeof *r); *(void **)m = r; ((int *)m)[1] = 0x51; return R(pthread_mutex_init)(r, &x); }
static pthread_mutex_t g_big = PTHREAD_MUTEX_INITIALIZER;
static void lazy(void *o, int cond) {   /* the static initialisers of QNX */
    int *w = o;
    if (w[1] != -1) return;
    R(pthread_mutex_lock)(&g_big);
    if (w[1] == -1 && !cond && w[0] == (int)0x80000000) { int t[2]; pthread_mutex_init((pthread_mutex_t *)t, 0); w[0] = t[0]; __sync_synchronize(); w[1] = t[1]; }
    if (w[1] == -1 && cond && w[0] == (int)0xfffffffb) { pthread_cond_t *r = malloc(sizeof *r); R(pthread_cond_init)(r, 0); w[0] = (int)r; __sync_synchronize(); w[1] = 0; }
    R(pthread_mutex_unlock)(&g_big);
}
static pthread_mutex_t *chk(void *m) { lazy(m, 0); if (((int *)m)[1] != 0x51) { write(2, "shim: mutex used without init\n", 30); abort(); } return M(m); }
int pthread_mutex_lock(pthread_mutex_t *m) { return R(pthread_mutex_lock)(chk(m)); }
int pthread_mutex_trylock(pthread_mutex_t *m) { return R(pthread_mutex_trylock)(chk(m)); }
int pthread_mutex_unlock(pthread_mutex_t *m) { return R(pthread_mutex_unlock)(chk(m)); }
int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }
int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a) { pthread_condattr_t x; R(pthread_condattr_init)(&x); if (a && *(const int *)a == 2) R(pthread_condattr_setclock)(&x, CLOCK_MONOTONIC); pthread_cond_t *r = malloc(sizeof *r); *(void **)c = r; ((int *)c)[1] = 0; return R(pthread_cond_init)(r, &x); }
int pthread_cond_destroy(pthread_cond_t *c) { (void)c; return 0; }
int pthread_cond_signal(pthread_cond_t *c) { return R(pthread_cond_signal)(C(c)); }
int pthread_cond_broadcast(pthread_cond_t *c) { return R(pthread_cond_broadcast)(C(c)); }
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) { return R(pthread_cond_wait)(C(c), chk(m)); }
int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *t) { int r = R(pthread_cond_timedwait)(C(c), chk(m), t); return r == ETIMEDOUT ? 260 : r; }
int clock_gettime(clockid_t c, struct timespec *t) { return R(clock_gettime)(c == 2 ? CLOCK_MONOTONIC : CLOCK_REALTIME, t); }
void *dlopen(const char *n, int f) { return R(dlopen)(n, f & 2 ? RTLD_NOW : RTLD_LAZY); }
int pthread_condattr_init(pthread_condattr_t *a) { *(int *)a = 0; return 0; }
int pthread_condattr_destroy(pthread_condattr_t *a) { (void)a; return 0; }
int pthread_condattr_setclock(pthread_condattr_t *a, clockid_t c) { *(int *)a = c; return 0; }
int pthread_setschedparam(pthread_t t, int p, const struct sched_param *s) { (void)t; (void)p; (void)s; return 0; }
/* streams */
int setvbuf(FILE *f, char *b, int m, size_t n) { return R(setvbuf)(F(f), b, m, n); }
void setbuf(FILE *f, char *b) { R(setbuf)(F(f), b); }
int fputc(int c, FILE *f) { return R(fputc)(c, F(f)); }
int ferror(FILE *f) { return R(ferror)(F(f)); }
int fclose(FILE *f) { return R(fclose)(F(f)); }
char *fgets(char *s, int n, FILE *f) { return R(fgets)(s, n, F(f)); }
int fwide(void *f, int m) { (void)f; (void)m; return -1; }
FILE *freopen(const char *p, const char *m, FILE *f) { return R(freopen)(p, m, F(f)); }
/* files */
struct qstat { unsigned ino, ino_hi; int size, size_hi; unsigned dev, rdev, uid, gid; int mtime, atime, ctime; unsigned mode, nlink; int bsz, nbl, blksize; unsigned blocks, blocks_hi; };
static int cv(int r, const struct stat64 *s, struct qstat *q) { if (r) return r; memset(q, 0, sizeof *q); q->ino = s->st_ino; q->size = s->st_size; q->size_hi = s->st_size >> 32; q->mtime = s->st_mtime; q->atime = s->st_atime; q->ctime = s->st_ctime; q->mode = s->st_mode; q->nlink = s->st_nlink; q->blocks = s->st_blocks; return 0; }
int q_stat(const char *p, void *q) __asm__("stat"); int q_stat(const char *p, void *q) { struct stat64 s; return cv(fstatat64(AT_FDCWD, p, &s, 0), &s, q); }
int q_stat64(const char *p, void *q) __asm__("stat64"); int q_stat64(const char *p, void *q) { return q_stat(p, q); }
int q_lstat(const char *p, void *q) __asm__("lstat"); int q_lstat(const char *p, void *q) { struct stat64 s; return cv(fstatat64(AT_FDCWD, p, &s, AT_SYMLINK_NOFOLLOW), &s, q); }
int q_fstat(int f, void *q) __asm__("fstat"); int q_fstat(int f, void *q) { struct stat64 s; return cv(fstatat64(f, "", &s, AT_EMPTY_PATH), &s, q); }
#include <dirent.h>
struct qde { unsigned ino, ino_hi; int off, off_hi; short reclen, namelen; char name[256]; };
static __thread struct qde g_de;
void *q_readdir(DIR *d) __asm__("readdir"); void *q_readdir(DIR *d) { struct dirent64 *e = R(readdir64)(d); if (!e) return 0; memset(&g_de, 0, sizeof g_de); g_de.namelen = strlen(e->d_name); strcpy(g_de.name, e->d_name); return &g_de; }
void *q_readdir64(DIR *d) __asm__("readdir64"); void *q_readdir64(DIR *d) { return q_readdir(d); }
#include <sys/mman.h>
#include <sys/syscall.h>
void *q_mmap(void *a, size_t l, int p, int f, int d, long o) __asm__("mmap"); void *q_mmap(void *a, size_t l, int p, int f, int d, long o) { return (void *)syscall(SYS_mmap2, a, l, p >> 8 & 7, f, d, o >> 12); }
void *q_mmap64(void *a, size_t l, int p, int f, int d, long long o) __asm__("mmap64"); void *q_mmap64(void *a, size_t l, int p, int f, int d, long long o) { return q_mmap(a, l, p, f, d, (long)o); }
int shm_open(const char *n, int q, mode_t m) { char p[300]; snprintf(p, sizeof p, "/dev/shm/%s", n + (*n == '/')); return R(open)(p, oflags(q), m); }
int fcntl(int fd, int c, ...) { va_list a; va_start(a, c); long v = va_arg(a, long); va_end(a); int r; if (c == 4) v = (v & 0x80 ? O_NONBLOCK : 0) | (v & 8 ? O_APPEND : 0); r = syscall(SYS_fcntl64, fd, c, v); if (c == 3 && r >= 0) r = (r & 3) | (r & O_NONBLOCK ? 0x80 : 0) | (r & O_APPEND ? 8 : 0); return r; }
size_t confstr(int n, char *b, size_t l) { return R(confstr)(n == 1 ? 0 : n, b, l); }
char *pathfind_r(const char *p, const char *n, void *c, char *b, size_t l) { (void)p; (void)n; (void)c; (void)b; (void)l; return 0; }
/* processes */
#include <signal.h>
#include <sys/wait.h>
static int sg(int s) { return s == 10 ? SIGBUS : s == 16 ? SIGUSR1 : s == 17 ? SIGUSR2 : s == 18 ? SIGCHLD : s; }
void (*signal(int s, void (*h)(int)))(int) { return R(signal)(sg(s), h); }
int kill(pid_t p, int s) { return R(kill)(p, sg(s)); }
pid_t waitpid(pid_t p, int *s, int o) { return R(waitpid)(p, s, o & 0x40 ? WNOHANG : 0); }
int spawn(const char *path, int n, const int *map, const void *inh, char *const *argv, char *const *envp) { extern char **environ; pid_t p = fork(); if (p) return p;
    int i, t[16]; for (i = 0; i < n; ++i) t[i] = syscall(SYS_fcntl64, map[i], F_DUPFD, 100); for (i = 0; i < n; ++i) dup2(t[i], i); for (i = n; i < 200; ++i) close(i); execve(path, argv, envp ? envp : environ); _exit(127); }
/* sockets: BSD addresses and option numbers */
#include <sys/socket.h>
static socklen_t sa(const void *q, void *l, socklen_t n) { memcpy(l, q, n); *(unsigned short *)l = ((const unsigned char *)q)[1]; return n; }
int bind(int f, const struct sockaddr *q, socklen_t n) { char b[128]; sa(q, b, n); return R(bind)(f, (void *)b, n); }
int connect(int f, const struct sockaddr *q, socklen_t n) { char b[128]; sa(q, b, n); int r = R(connect)(f, (void *)b, n); if (r < 0 && errno == EINPROGRESS) errno = 236; return r; }
int setsockopt(int f, int l, int o, const void *v, socklen_t n) { if (l == 0xffff) { l = SOL_SOCKET; o = o == 4 ? SO_REUSEADDR : o == 0x20 ? SO_BROADCAST : o == 0x1005 ? SO_SNDTIMEO : o == 0x1006 ? SO_RCVTIMEO : o == 0x1001 ? SO_SNDBUF : o == 0x1002 ? SO_RCVBUF : o; } return R(setsockopt)(f, l, o, v, n); }
static void sb(void *l) { unsigned short fam = *(unsigned short *)l; ((unsigned char *)l)[0] = 16; ((unsigned char *)l)[1] = (unsigned char)fam; }
int getsockopt(int f, int l, int o, void *v, socklen_t *n) { if (l == 0xffff) { l = SOL_SOCKET; if (o == 0x1007) o = SO_ERROR; } return R(getsockopt)(f, l, o, v, n); }
ssize_t sendto(int f, const void *p, size_t c, int g, const struct sockaddr *q, socklen_t n) { char b[128]; sa(q, b, n); return R(sendto)(f, p, c, 0, (void *)b, n); }
ssize_t recvfrom(int f, void *p, size_t c, int g, struct sockaddr *q, socklen_t *n) { ssize_t r = R(recvfrom)(f, p, c, 0, q, n); if (r >= 0 && q) sb(q); return r; }
int getifaddrs(void **l) { *l = 0; return -1; }
void freeifaddrs(void *l) {}
/* names of QNX's C library that qcc's static parts use */
#include <math.h>
double _Log(double x, int dec) { return dec ? log10(x) : log(x); }
double _Sin(double x, unsigned q) { return (q & 3) == 0 ? sin(x) : (q & 3) == 1 ? cos(x) : (q & 3) == 2 ? -sin(x) : -cos(x); }
unsigned __stackavail(void) { return 1 << 20; }
/* the Apple authentication chip as a file: registers 00 (version), 30 (length), 31.. (certificate) */
static int g_acp = -1, g_reg;
int open64(const char *p, int q, ...) { va_list a; va_start(a, q); int m = va_arg(a, int); va_end(a); return open(p, q, m); }
int acp_fd(void) { if (g_acp < 0) g_acp = syscall(SYS_open, "/dev/null", O_RDWR); return g_acp; }
ssize_t write(int f, const void *b, size_t n) { if (f == g_acp && f >= 0) { g_reg = *(const unsigned char *)b; return n; } return syscall(SYS_write, f, b, n); }
ssize_t read(int f, void *b, size_t n) { if (f == g_acp && f >= 0) { unsigned char *o = b; size_t i; for (i = 0; i < n; ++i) o[i] = g_reg == 0 ? "\3\1\2\0"[i & 3] : g_reg == 0x30 ? "\1\0"[i & 1] : (unsigned char)(g_reg * 7 + i); return n; } n = syscall(SYS_read, f, b, n); return (ssize_t)n == -1 && errno == ECONNRESET ? 0 : n; /* Linux local sockets only: closed with unread data */ }
/* data that qcc-built programs copy (the published valinet files; "errnO": their errno, renamed for this test) */
int errnO; void *_Files[16] = {_Stdin, _Stdout, _Stderr};
static short g_ct[257]; short *_Ctype = g_ct + 1;
__attribute__((constructor)) static void ct(void) { int c; for (c = 0; c < 128; ++c) g_ct[c + 1] = (c >= '0' && c <= '9' ? 0x20 : 0) | (c >= 'a' && c <= 'z' ? 0x10 : 0) | (c >= 'A' && c <= 'Z' ? 2 : 0) |
    ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') ? 1 : 0) | (c == ' ' ? 4 : 0) | (c >= 9 && c <= 13 ? 0x40 : 0) | (c > 32 && c < 127 && !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) ? 8 : 0) | (c < 9 || (c > 13 && c < 32) || c == 127 ? 0x80 : 0); }