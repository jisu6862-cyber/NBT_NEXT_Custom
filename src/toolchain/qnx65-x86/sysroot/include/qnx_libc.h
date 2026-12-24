/* qnx_libc.h - declarations of the QNX 6.5 x86 C library as the car's /boot/lib/libc.so.3, /lib/libm.so.2 and
   /lib/libsocket.so.3 export it, with QNX type sizes, struct layouts and constant values. Written for the NBT HUD
   build with the stock GCC (no QNX SDP headers used). Every header in this folder includes this one file.
   Values marked (car) were checked on the car; the others follow QNX/BSD conventions and are only used by code that
   does not run in the 6WA HUD path. */
#ifndef QNX_LIBC_H
#define QNX_LIBC_H

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#define QNX_NOEXCEPT throw()
#else
#define QNX_NOEXCEPT
#endif

#define __QNX__ 1
#define __QNXNTO__ 1

/* ---- basic types (QNX: 32-bit everything, signed time_t) ---- */
typedef int ssize_t;
typedef long off_t;
typedef long long off64_t;
typedef int pid_t;
typedef int uid_t;
typedef int gid_t;
typedef unsigned int mode_t;
typedef unsigned int dev_t;
typedef unsigned int ino_t;
typedef unsigned int nlink_t;
typedef long time_t;
typedef unsigned long clock_t;
typedef int clockid_t;
typedef int timer_t;
typedef long suseconds_t;
typedef unsigned int useconds_t;
typedef unsigned int socklen_t;
typedef unsigned char sa_family_t;
typedef unsigned short in_port_t;
typedef unsigned int in_addr_t;
typedef int sig_atomic_t;
typedef int intptr_compat_t;
typedef unsigned long long blkcnt_compat_t;
#ifndef __cplusplus
typedef unsigned int wchar_t_compat;
#endif
typedef unsigned int wint_t;
typedef struct { int __fillers[6]; } mbstate_t;
typedef struct { unsigned int __bits[2]; } sigset_t;

struct timespec { time_t tv_sec; long tv_nsec; };
struct timeval { time_t tv_sec; suseconds_t tv_usec; };
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; const char *tm_zone; };

/* ---- errno (QNX numbering; BSD socket errors at 200+) ---- */
int *__get_errno_ptr(void) QNX_NOEXCEPT;
#define errno (*__get_errno_ptr())
#define EOK 0
#define EPERM 1
#define ENOENT 2
#define ESRCH 3
#define EINTR 4
#define EIO 5
#define ENXIO 6
#define E2BIG 7
#define ENOEXEC 8
#define EBADF 9
#define ECHILD 10
#define EAGAIN 11
#define EWOULDBLOCK EAGAIN
#define ENOMEM 12
#define EACCES 13
#define EFAULT 14
#define EBUSY 16
#define EEXIST 17
#define EXDEV 18
#define ENODEV 19
#define ENOTDIR 20
#define EISDIR 21
#define EINVAL 22
#define ENFILE 23
#define EMFILE 24
#define ENOTTY 25
#define EFBIG 27
#define ENOSPC 28
#define ESPIPE 29
#define EROFS 30
#define EMLINK 31
#define EPIPE 32
#define EDOM 33
#define ERANGE 34
#define EDEADLK 45
#define ENOLCK 46
#define ENOTSUP 48
#define EILSEQ 88
#define ENOSYS 89
#define ENAMETOOLONG 78
#define EOVERFLOW 79
#define ENOTEMPTY 93
#define EINPROGRESS 236
#define EALREADY 237
#define ENOTSOCK 238
#define EADDRINUSE 248
#define ECONNABORTED 253
#define ECONNRESET 254
#define ENOBUFS 255
#define EISCONN 256
#define ENOTCONN 257
#define ETIMEDOUT 260
#define ECONNREFUSED 261
#define EHOSTUNREACH 265
/* from the message table in the car's libc (2026-12-15) */
#define ENOTBLK 15
#define ETXTBSY 26
#define ENOMSG 35
#define EIDRM 36
#define ECANCELED 47
#define EDQUOT 49
#define EOWNERDEAD 58
#define ENOSTR 60
#define ENODATA 61
#define ETIME 62
#define ENOSR 63
#define ENOLINK 67
#define EPROTO 71
#define EMULTIHOP 74
#define EBADMSG 77
#define ELOOP 90
#define EOPNOTSUPP 103
#define EDESTADDRREQ 239
#define EMSGSIZE 240
#define EPROTOTYPE 241
#define ENOPROTOOPT 242
#define EPROTONOSUPPORT 243
#define ESOCKTNOSUPPORT 244
#define EPFNOSUPPORT 246
#define EAFNOSUPPORT 247
#define EADDRNOTAVAIL 249
#define ENETDOWN 250
#define ENETUNREACH 251
#define ENETRESET 252
#define ESHUTDOWN 258
#define EHOSTDOWN 264

/* ---- stdio (FILE is opaque; stdout is the object _Stdout in libc) (car) ---- */
typedef struct _Filet FILE;
typedef long fpos_t;
extern FILE _Stdin, _Stdout, _Stderr;
#define stdin (&_Stdin)
#define stdout (&_Stdout)
#define stderr (&_Stderr)
#define EOF (-1)
#define BUFSIZ 1024
#define FILENAME_MAX 255
#define FOPEN_MAX 16
#define L_tmpnam 255
#define TMP_MAX 238328
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
int printf(const char *, ...);
int fprintf(FILE *, const char *, ...);
int sprintf(char *, const char *, ...);
int snprintf(char *, size_t, const char *, ...);
int vprintf(const char *, va_list);
int vfprintf(FILE *, const char *, va_list);
int vsprintf(char *, const char *, va_list);
int vsnprintf(char *, size_t, const char *, va_list);
int scanf(const char *, ...);
int fscanf(FILE *, const char *, ...);
int sscanf(const char *, const char *, ...);
int vscanf(const char *, va_list);
int vfscanf(FILE *, const char *, va_list);
int vsscanf(const char *, const char *, va_list);
int puts(const char *);
int fputs(const char *, FILE *);
int fputc(int, FILE *);
int putc(int, FILE *);
int putchar(int);
int fgetc(FILE *);
int getc(FILE *);
int getchar(void);
char *fgets(char *, int, FILE *);
int ungetc(int, FILE *);
size_t fread(void *, size_t, size_t, FILE *);
size_t fwrite(const void *, size_t, size_t, FILE *);
FILE *fopen(const char *, const char *);
FILE *freopen(const char *, const char *, FILE *);
FILE *fdopen(int, const char *);
int fclose(FILE *);
int fflush(FILE *);
int fseek(FILE *, long, int);
long ftell(FILE *);
void rewind(FILE *);
int fgetpos(FILE *, fpos_t *);
int fsetpos(FILE *, const fpos_t *);
int feof(FILE *);
int ferror(FILE *);
void clearerr(FILE *);
int fileno(FILE *);
void perror(const char *);
int remove(const char *);
int rename(const char *, const char *);
FILE *tmpfile(void);
/* not in the car's libc.so: rt/qnxextra.c has them (qcc takes them from its static libc) */
FILE *popen(const char *, const char *);
int pclose(FILE *);
char *tmpnam(char *);
void setbuf(FILE *, char *);
int setvbuf(FILE *, char *, int, size_t);

/* ---- stdlib ---- */
typedef struct { int quot, rem; } div_t;
typedef struct { long quot, rem; } ldiv_t;
typedef struct { long long quot, rem; } lldiv_t;
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 32767
#define MB_CUR_MAX 1
void *malloc(size_t) QNX_NOEXCEPT;
void *calloc(size_t, size_t) QNX_NOEXCEPT;
void *realloc(void *, size_t) QNX_NOEXCEPT;
void free(void *) QNX_NOEXCEPT;
void *memalign(size_t, size_t) QNX_NOEXCEPT;
int posix_memalign(void **, size_t, size_t) QNX_NOEXCEPT;
/* C11 name, not in the car's libc: memalign does the same */
static inline void *aligned_alloc(size_t __a, size_t __n) QNX_NOEXCEPT { return memalign(__a, __n); }
void abort(void) QNX_NOEXCEPT __attribute__((noreturn));
void exit(int) QNX_NOEXCEPT __attribute__((noreturn));
void _exit(int) __attribute__((noreturn));
void _Exit(int) QNX_NOEXCEPT __attribute__((noreturn));
int atexit(void (*)(void)) QNX_NOEXCEPT;
int at_quick_exit(void (*)(void)) QNX_NOEXCEPT;
void quick_exit(int) QNX_NOEXCEPT __attribute__((noreturn));
char *getenv(const char *) QNX_NOEXCEPT;
int setenv(const char *, const char *, int) QNX_NOEXCEPT;
int unsetenv(const char *) QNX_NOEXCEPT;
int putenv(char *) QNX_NOEXCEPT;
int system(const char *);
int atoi(const char *) QNX_NOEXCEPT;
long atol(const char *) QNX_NOEXCEPT;
long long atoll(const char *) QNX_NOEXCEPT;
double atof(const char *) QNX_NOEXCEPT;
long strtol(const char *, char **, int) QNX_NOEXCEPT;
unsigned long strtoul(const char *, char **, int) QNX_NOEXCEPT;
long long strtoll(const char *, char **, int) QNX_NOEXCEPT;
unsigned long long strtoull(const char *, char **, int) QNX_NOEXCEPT;
double strtod(const char *, char **) QNX_NOEXCEPT;
float strtof(const char *, char **) QNX_NOEXCEPT;
long double strtold(const char *, char **) QNX_NOEXCEPT;
int abs(int) QNX_NOEXCEPT;
long labs(long) QNX_NOEXCEPT;
long long llabs(long long) QNX_NOEXCEPT;
div_t div(int, int) QNX_NOEXCEPT;
ldiv_t ldiv(long, long) QNX_NOEXCEPT;
lldiv_t lldiv(long long, long long) QNX_NOEXCEPT;
int rand(void) QNX_NOEXCEPT;
void srand(unsigned) QNX_NOEXCEPT;
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
void *bsearch(const void *, const void *, size_t, size_t, int (*)(const void *, const void *));
int mblen(const char *, size_t) QNX_NOEXCEPT;
int mbtowc(wchar_t *, const char *, size_t) QNX_NOEXCEPT;
int wctomb(char *, wchar_t) QNX_NOEXCEPT;
size_t mbstowcs(wchar_t *, const char *, size_t) QNX_NOEXCEPT;
size_t wcstombs(char *, const wchar_t *, size_t) QNX_NOEXCEPT;
char *realpath(const char *, char *) QNX_NOEXCEPT;
void *alloca(size_t);
#define alloca(n) __builtin_alloca(n)

/* ---- string ---- */
void *memcpy(void *, const void *, size_t) QNX_NOEXCEPT;
void *memmove(void *, const void *, size_t) QNX_NOEXCEPT;
void *memset(void *, int, size_t) QNX_NOEXCEPT;
int memcmp(const void *, const void *, size_t) QNX_NOEXCEPT;
size_t strlen(const char *) QNX_NOEXCEPT;
char *strcpy(char *, const char *) QNX_NOEXCEPT;
char *strncpy(char *, const char *, size_t) QNX_NOEXCEPT;
char *strcat(char *, const char *) QNX_NOEXCEPT;
char *strncat(char *, const char *, size_t) QNX_NOEXCEPT;
int strcmp(const char *, const char *) QNX_NOEXCEPT;
int strncmp(const char *, const char *, size_t) QNX_NOEXCEPT;
int strcoll(const char *, const char *) QNX_NOEXCEPT;
size_t strxfrm(char *, const char *, size_t) QNX_NOEXCEPT;
size_t strspn(const char *, const char *) QNX_NOEXCEPT;
size_t strcspn(const char *, const char *) QNX_NOEXCEPT;
char *strtok(char *, const char *) QNX_NOEXCEPT;
char *strtok_r(char *, const char *, char **) QNX_NOEXCEPT;
char *strerror(int) QNX_NOEXCEPT;
char *strdup(const char *) QNX_NOEXCEPT;
size_t strnlen(const char *, size_t) QNX_NOEXCEPT;
int strcasecmp(const char *, const char *) QNX_NOEXCEPT;
int strncasecmp(const char *, const char *, size_t) QNX_NOEXCEPT;
#ifdef __cplusplus
}
/* C++: the const-correct overloads libstdc++ <cstring> expects from a C library that has them */
extern "C++" {
inline const void *memchr(const void *s, int c, size_t n) { return __builtin_memchr(s, c, n); }
inline void *memchr(void *s, int c, size_t n) { return const_cast<void *>(__builtin_memchr(s, c, n)); }
inline const char *strchr(const char *s, int c) { return __builtin_strchr(s, c); }
inline char *strchr(char *s, int c) { return const_cast<char *>(__builtin_strchr(s, c)); }
inline const char *strrchr(const char *s, int c) { return __builtin_strrchr(s, c); }
inline char *strrchr(char *s, int c) { return const_cast<char *>(__builtin_strrchr(s, c)); }
inline const char *strpbrk(const char *s, const char *a) { return __builtin_strpbrk(s, a); }
inline char *strpbrk(char *s, const char *a) { return const_cast<char *>(__builtin_strpbrk(s, a)); }
inline const char *strstr(const char *s, const char *a) { return __builtin_strstr(s, a); }
inline char *strstr(char *s, const char *a) { return const_cast<char *>(__builtin_strstr(s, a)); }
}
#define __CORRECT_ISO_CPP_STRING_H_PROTO 1
extern "C" {
#else
void *memchr(const void *, int, size_t);
char *strchr(const char *, int);
char *strrchr(const char *, int);
char *strpbrk(const char *, const char *);
char *strstr(const char *, const char *);
#endif

/* ---- ctype ---- */
int isalnum(int) QNX_NOEXCEPT; int isalpha(int) QNX_NOEXCEPT; int iscntrl(int) QNX_NOEXCEPT; int isdigit(int) QNX_NOEXCEPT;
int isgraph(int) QNX_NOEXCEPT; int islower(int) QNX_NOEXCEPT; int isprint(int) QNX_NOEXCEPT; int ispunct(int) QNX_NOEXCEPT;
int isspace(int) QNX_NOEXCEPT; int isupper(int) QNX_NOEXCEPT; int isxdigit(int) QNX_NOEXCEPT; int isblank(int) QNX_NOEXCEPT;
int tolower(int) QNX_NOEXCEPT; int toupper(int) QNX_NOEXCEPT;

/* ---- time ---- */
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 2          /* (car) */
#define CLOCKS_PER_SEC 1000
time_t time(time_t *) QNX_NOEXCEPT;
clock_t clock(void) QNX_NOEXCEPT;
double difftime(time_t, time_t) QNX_NOEXCEPT;
time_t mktime(struct tm *) QNX_NOEXCEPT;
struct tm *gmtime(const time_t *) QNX_NOEXCEPT;
struct tm *localtime(const time_t *) QNX_NOEXCEPT;
struct tm *gmtime_r(const time_t *, struct tm *) QNX_NOEXCEPT;
struct tm *localtime_r(const time_t *, struct tm *) QNX_NOEXCEPT;
char *asctime(const struct tm *) QNX_NOEXCEPT;
char *ctime(const time_t *) QNX_NOEXCEPT;
size_t strftime(char *, size_t, const char *, const struct tm *) QNX_NOEXCEPT;
int clock_gettime(clockid_t, struct timespec *) QNX_NOEXCEPT;
int nanosleep(const struct timespec *, struct timespec *);
int gettimeofday(struct timeval *, void *) QNX_NOEXCEPT;
int timespec_get(struct timespec *, int) QNX_NOEXCEPT;

/* ---- unistd / fcntl ---- */
#define STDIN_FILENO 0
/* what the car's libc offers (clock_gettime, nanosleep, pthread_*) */
#define _POSIX_VERSION 200112L
#define _POSIX_THREAD_SAFE_FUNCTIONS 200112L
#define _POSIX_TIMERS 200112L
#define _POSIX_MONOTONIC_CLOCK 200112L
#define _POSIX_THREADS 200112L
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_ACCMODE 3
#define O_APPEND 0x0008
#define O_NONBLOCK 0x0080
#define O_CREAT 0x0100            /* (car) */
#define O_TRUNC 0x0200            /* (car) */
#define O_EXCL 0x0400
#define O_NOCTTY 0x0800
#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define FD_CLOEXEC 1
#define _SC_PAGESIZE 11
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
ssize_t pread(int, void *, size_t, off_t);
ssize_t pwrite(int, const void *, size_t, off_t);
int open(const char *, int, ...);
int creat(const char *, mode_t);
int close(int);
off_t lseek(int, off_t, int) QNX_NOEXCEPT;
int fcntl(int, int, ...);
int pipe(int[2]) QNX_NOEXCEPT;
int dup(int) QNX_NOEXCEPT;
int dup2(int, int) QNX_NOEXCEPT;
int unlink(const char *) QNX_NOEXCEPT;
int rmdir(const char *) QNX_NOEXCEPT;
int access(const char *, int) QNX_NOEXCEPT;
int chdir(const char *) QNX_NOEXCEPT;
char *getcwd(char *, size_t) QNX_NOEXCEPT;
pid_t getpid(void) QNX_NOEXCEPT;
pid_t getppid(void) QNX_NOEXCEPT;
uid_t getuid(void) QNX_NOEXCEPT;
unsigned sleep(unsigned);
int usleep(useconds_t);
int isatty(int) QNX_NOEXCEPT;
ssize_t readlink(const char *, char *, size_t) QNX_NOEXCEPT;
long sysconf(int) QNX_NOEXCEPT;
int fsync(int);
int ftruncate(int, off_t) QNX_NOEXCEPT;
int execv(const char *, char *const[]) QNX_NOEXCEPT;
int execvp(const char *, char *const[]) QNX_NOEXCEPT;
pid_t fork(void) QNX_NOEXCEPT;
int execl(const char *, const char *, ...) QNX_NOEXCEPT;
unsigned alarm(unsigned) QNX_NOEXCEPT;
pid_t setsid(void) QNX_NOEXCEPT;
int setpgid(pid_t, pid_t) QNX_NOEXCEPT;
uid_t geteuid(void) QNX_NOEXCEPT;
size_t confstr(int, char *, size_t) QNX_NOEXCEPT;
#define _CS_PATH 1
extern char **environ;

/* ---- sys/stat: QNX 6.5 32-bit layout (ino/size as lo,hi pairs); only st_mode/st_size are read here ---- */
struct stat {
    ino_t st_ino; ino_t st_ino_hi;
    off_t st_size; off_t st_size_hi;
    dev_t st_dev; dev_t st_rdev;
    uid_t st_uid; gid_t st_gid;
    time_t st_mtime; time_t st_atime; time_t st_ctime;
    mode_t st_mode;
    nlink_t st_nlink;
    int st_blocksize;
    int st_nblocks;
    int st_blksize;
    unsigned int st_blocks; unsigned int st_blocks_hi;
    int __spare[8];           /* room: never smaller than the library's struct */
};
#define S_IFMT 0xF000
#define S_IFIFO 0x1000
#define S_IFCHR 0x2000
#define S_IFDIR 0x4000
#define S_IFBLK 0x6000
#define S_IFREG 0x8000
#define S_IFLNK 0xA000
#define S_IFSOCK 0xC000
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 070
#define S_IRGRP 040
#define S_IWGRP 020
#define S_IRWXO 07
#define S_IROTH 04
#define S_IWOTH 02
int stat(const char *, struct stat *) QNX_NOEXCEPT;
int fstat(int, struct stat *) QNX_NOEXCEPT;
int lstat(const char *, struct stat *) QNX_NOEXCEPT;
int mkdir(const char *, mode_t) QNX_NOEXCEPT;
int mkfifo(const char *, mode_t) QNX_NOEXCEPT;
int chmod(const char *, mode_t) QNX_NOEXCEPT;
mode_t umask(mode_t) QNX_NOEXCEPT;

/* ---- signals / wait / spawn ---- */
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGFPE 8
#define SIGKILL 9
#define SIGBUS 10
#define SIGSEGV 11
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGUSR1 16
#define SIGUSR2 17
#define SIGCHLD 18
#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)
#define WNOHANG 0x0040
#define WIFEXITED(s) (((s) & 0xff) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WIFSIGNALED(s) (((s) & 0xff) != 0 && ((s) & 0xff) != 0x7f)
#define WTERMSIG(s) ((s) & 0x7f)
typedef void (*sighandler_t)(int);
sighandler_t signal(int, sighandler_t) QNX_NOEXCEPT;
int raise(int) QNX_NOEXCEPT;
int kill(pid_t, int) QNX_NOEXCEPT;
pid_t waitpid(pid_t, int *, int);
pid_t wait(int *);
typedef struct { int __opaque[16]; } posix_spawnattr_t;
typedef struct { void *__opaque[16]; } posix_spawn_file_actions_t;
int posix_spawn(pid_t *, const char *, const posix_spawn_file_actions_t *, const posix_spawnattr_t *, char *const[], char *const[]);
int posix_spawnp(pid_t *, const char *, const posix_spawn_file_actions_t *, const posix_spawnattr_t *, char *const[], char *const[]);
int posix_spawn_file_actions_init(posix_spawn_file_actions_t *);
int posix_spawn_file_actions_destroy(posix_spawn_file_actions_t *);
int posix_spawn_file_actions_addclose(posix_spawn_file_actions_t *, int);
int posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *, int, int);
int posix_spawn_file_actions_addopen(posix_spawn_file_actions_t *, int, const char *, int, mode_t);

/* ---- pthread: QNX sync_t objects; attribute objects only by pointer (oversized here) ---- */
typedef int pthread_t;
typedef struct { int __count; unsigned __owner; } pthread_mutex_t;
typedef struct { int __count; unsigned __owner; } pthread_cond_t;
typedef struct { int __opaque[32]; } pthread_attr_t;
typedef struct { int __opaque[8]; } pthread_mutexattr_t;
typedef struct { int __opaque[8]; } pthread_condattr_t;
typedef int pthread_key_t;
typedef struct { int __once; int __lock[2]; } pthread_once_t;   /* zero = not run yet; first word read from the car's libc */
#define PTHREAD_ONCE_INIT { 0, { 0, 0 } }
#define PTHREAD_MUTEX_RECURSIVE 2   /* (car: pthread_mutexattr_settype) */
struct sched_param { int sched_priority; int sched_curpriority; int __spare[8]; };
#define PTHREAD_CREATE_JOINABLE 0x00
#define PTHREAD_CREATE_DETACHED 0x01
/* the values qcc-built programs carry in .data (nbt_carplay g_m, libnbt_a2i_shim.so g_m / g_c, 2026-12-15) */
#define PTHREAD_MUTEX_INITIALIZER { (int)0x80000000, 0xffffffffu }
#define PTHREAD_COND_INITIALIZER { (int)0xfffffffb, 0xffffffffu }
#define SCHED_FIFO 1
#define SCHED_RR 2                  /* (nbt_carplay raise_priority_to) */
#define SCHED_OTHER 3
int pthread_getschedparam(pthread_t, int *, struct sched_param *) QNX_NOEXCEPT;
int pthread_setschedparam(pthread_t, int, const struct sched_param *) QNX_NOEXCEPT;
int pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *) QNX_NOEXCEPT;
int pthread_join(pthread_t, void **);
int pthread_detach(pthread_t) QNX_NOEXCEPT;
pthread_t pthread_self(void) QNX_NOEXCEPT;
int pthread_equal(pthread_t, pthread_t) QNX_NOEXCEPT;
int pthread_attr_init(pthread_attr_t *) QNX_NOEXCEPT;
int pthread_attr_destroy(pthread_attr_t *) QNX_NOEXCEPT;
int pthread_attr_setdetachstate(pthread_attr_t *, int) QNX_NOEXCEPT;
int pthread_attr_setstacksize(pthread_attr_t *, size_t) QNX_NOEXCEPT;
int pthread_mutex_init(pthread_mutex_t *, const pthread_mutexattr_t *) QNX_NOEXCEPT;
int pthread_mutex_destroy(pthread_mutex_t *) QNX_NOEXCEPT;
int pthread_mutex_lock(pthread_mutex_t *) QNX_NOEXCEPT;
int pthread_mutex_trylock(pthread_mutex_t *) QNX_NOEXCEPT;
int pthread_mutex_unlock(pthread_mutex_t *) QNX_NOEXCEPT;
int pthread_cond_init(pthread_cond_t *, const pthread_condattr_t *) QNX_NOEXCEPT;
int pthread_cond_destroy(pthread_cond_t *) QNX_NOEXCEPT;
int pthread_cond_signal(pthread_cond_t *) QNX_NOEXCEPT;
int pthread_cond_broadcast(pthread_cond_t *) QNX_NOEXCEPT;
int pthread_cond_wait(pthread_cond_t *, pthread_mutex_t *);
int pthread_cond_timedwait(pthread_cond_t *, pthread_mutex_t *, const struct timespec *);
int pthread_condattr_init(pthread_condattr_t *) QNX_NOEXCEPT;
int pthread_condattr_destroy(pthread_condattr_t *) QNX_NOEXCEPT;
int pthread_condattr_setclock(pthread_condattr_t *, clockid_t) QNX_NOEXCEPT;
int pthread_key_create(pthread_key_t *, void (*)(void *)) QNX_NOEXCEPT;
void *pthread_getspecific(pthread_key_t) QNX_NOEXCEPT;
int pthread_setspecific(pthread_key_t, const void *) QNX_NOEXCEPT;
int pthread_key_delete(pthread_key_t) QNX_NOEXCEPT;
int pthread_mutexattr_init(pthread_mutexattr_t *) QNX_NOEXCEPT;
int pthread_mutexattr_destroy(pthread_mutexattr_t *) QNX_NOEXCEPT;
int pthread_mutexattr_settype(pthread_mutexattr_t *, int) QNX_NOEXCEPT;
int pthread_once(pthread_once_t *, void (*)(void));
int sched_yield(void) QNX_NOEXCEPT;

/* ---- dlfcn (car) ---- */
#define RTLD_LAZY 0x0001
#define RTLD_NOW 0x0002
#define RTLD_GLOBAL 0x0100
#define RTLD_LOCAL 0x0200
void *dlopen(const char *, int) QNX_NOEXCEPT;
void *dlsym(void *, const char *) QNX_NOEXCEPT;
int dlclose(void *) QNX_NOEXCEPT;
char *dlerror(void) QNX_NOEXCEPT;

/* ---- select / poll ---- */
/* select: one bit per descriptor in 32-bit words (nbt_fifo_http) */
#define FD_SETSIZE 256
typedef struct { unsigned int fds_bits[FD_SETSIZE / 32]; } fd_set;
#define FD_ZERO(s) ((void)__builtin_memset((s), 0, sizeof(fd_set)))
#define FD_SET(n, s) ((void)((s)->fds_bits[(unsigned)(n) / 32] |= 1u << ((unsigned)(n) % 32)))
#define FD_CLR(n, s) ((void)((s)->fds_bits[(unsigned)(n) / 32] &= ~(1u << ((unsigned)(n) % 32))))
#define FD_ISSET(n, s) (((s)->fds_bits[(unsigned)(n) / 32] >> ((unsigned)(n) % 32)) & 1)
int select(int, fd_set *, fd_set *, fd_set *, struct timeval *);
#define POLLIN 0x0001
#define POLLPRI 0x0002
#define POLLOUT 0x0004
#define POLLERR 0x0008
#define POLLHUP 0x0010
#define POLLNVAL 0x0020
struct pollfd { int fd; short events; short revents; };
typedef unsigned int nfds_t;
int poll(struct pollfd *, nfds_t, int);

/* ---- locale (libstdc++ asks for these names; the "C" locale only) ---- */
struct lconv { char *decimal_point, *thousands_sep, *grouping, *int_curr_symbol, *currency_symbol, *mon_decimal_point,
               *mon_thousands_sep, *mon_grouping, *positive_sign, *negative_sign; char int_frac_digits, frac_digits,
               p_cs_precedes, p_sep_by_space, n_cs_precedes, n_sep_by_space, p_sign_posn, n_sign_posn; };
#define LC_ALL 0
#define LC_COLLATE 1
#define LC_CTYPE 2
#define LC_MONETARY 3
#define LC_NUMERIC 4
#define LC_TIME 5
#define LC_MESSAGES 6
char *setlocale(int, const char *) QNX_NOEXCEPT;
struct lconv *localeconv(void) QNX_NOEXCEPT;
/* libstdc++'s GNU locale model names these; QNX has none of them, so nothing here may call them (the build's final
   check fails if anything does) */
typedef struct __locale_struct *__locale_t;
typedef __locale_t locale_t;
locale_t uselocale(locale_t) QNX_NOEXCEPT;
locale_t newlocale(int, const char *, locale_t) QNX_NOEXCEPT;
void freelocale(locale_t) QNX_NOEXCEPT;
locale_t duplocale(locale_t) QNX_NOEXCEPT;
char *gets(char *);

/* ---- setjmp (declared only) ---- */
typedef int jmp_buf[16];
int setjmp(jmp_buf);
void longjmp(jmp_buf, int) __attribute__((noreturn));

/* ---- wide characters: declarations only (libstdc++ built with wchar_t support off) ---- */
#define WEOF ((wint_t)-1)

#ifdef __cplusplus
}
#endif
#endif
