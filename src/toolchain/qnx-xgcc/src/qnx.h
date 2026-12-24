/* qnx.h - the few QNX 6.5 libc declarations our programs use (own minimal header, not from the QNX SDP). */
#ifndef QNX_MIN_H
#define QNX_MIN_H
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
typedef int ssize_t;
typedef int32_t time_t;
struct timespec { time_t tv_sec; long tv_nsec; };
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0x100
#define O_TRUNC  0x200
#define CLOCK_REALTIME  0
#define CLOCK_MONOTONIC 2
int printf(const char *, ...);
int snprintf(char *, size_t, const char *, ...);
int puts(const char *);
int open(const char *, int, ...);
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
int close(int);
int usleep(unsigned int);
int clock_gettime(int, struct timespec *);
void *malloc(size_t);
void free(void *);
int strcmp(const char *, const char *);
size_t strlen(const char *);
void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
char *dlerror(void);
int getpid(void);
void exit(int);
/* added for the MOST sender */
void *calloc(size_t, size_t);
char *getenv(const char *);
unsigned long strtoul(const char *, char **, int);
int fflush(void *);
int mkfifo(const char *, int);
int unlink(const char *);
typedef int pthread_t;
int pthread_create(pthread_t *, const void *, void *(*)(void *), void *);
int pthread_detach(pthread_t);
/* added for shmtail (car libc exports mmap64 only) */
void *mmap64(void *, size_t, int, int, int, long long);
#define mmap(a, l, p, f, d, o) mmap64(a, l, p, f, d, (long long)(o))
#define PROT_READ  0x100   /* QNX value */
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)
#define RTLD_NOW    0x0002
#define RTLD_GLOBAL 0x0100
#endif