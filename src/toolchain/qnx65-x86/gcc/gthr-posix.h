// gthr.h - libstdc++'s thread layer for QNX 6.5 (our own). Mutexes are set up by function, not by a constant, so no
// QNX constant is guessed. 2 = recursive was read from pthread_mutexattr_settype in the car's libc.
#ifndef GCC_GTHR_POSIX_H
#define GCC_GTHR_POSIX_H
#include <pthread.h>
#define __GTHREADS 1
#define __GTHREADS_CXX0X 1
#define __GTHREAD_TIME_INIT {0,0}
#define __GTHREAD_HAS_COND 1
typedef pthread_t __gthread_t;
typedef pthread_key_t __gthread_key_t;
typedef pthread_once_t __gthread_once_t;
typedef pthread_mutex_t __gthread_mutex_t;
typedef pthread_mutex_t __gthread_recursive_mutex_t;
typedef pthread_cond_t __gthread_cond_t;
typedef struct timespec __gthread_time_t;
#define __GTHREAD_ONCE_INIT PTHREAD_ONCE_INIT
#define __GTHREAD_MUTEX_INIT_FUNCTION __gthread_mutex_init_function
#define __GTHREAD_RECURSIVE_MUTEX_INIT_FUNCTION __gthread_recursive_mutex_init_function
#define __GTHREAD_COND_INIT_FUNCTION __gthread_cond_init_function
static inline int __gthread_active_p(void) { return 1; }
static inline int __gthread_create(__gthread_t *t, void *(*f)(void *), void *a) { return pthread_create(t, 0, f, a); }
static inline int __gthread_join(__gthread_t t, void **r) { return pthread_join(t, r); }
static inline int __gthread_detach(__gthread_t t) { return pthread_detach(t); }
static inline int __gthread_equal(__gthread_t a, __gthread_t b) { return pthread_equal(a, b); }
static inline __gthread_t __gthread_self(void) { return pthread_self(); }
static inline int __gthread_yield(void) { return sched_yield(); }
static inline int __gthread_cond_timedwait(__gthread_cond_t *c, __gthread_mutex_t *m, const __gthread_time_t *t) { return pthread_cond_timedwait(c, m, t); }
static inline int __gthread_once(__gthread_once_t *o, void (*f)(void)) { return pthread_once(o, f); }
static inline int __gthread_key_create(__gthread_key_t *k, void (*d)(void *)) { return pthread_key_create(k, d); }
static inline int __gthread_key_delete(__gthread_key_t k) { return pthread_key_delete(k); }
static inline void *__gthread_getspecific(__gthread_key_t k) { return pthread_getspecific(k); }
static inline int __gthread_setspecific(__gthread_key_t k, const void *p) { return pthread_setspecific(k, p); }
static inline void __gthread_mutex_init_function(__gthread_mutex_t *m) { pthread_mutex_init(m, 0); }
static inline int __gthread_mutex_destroy(__gthread_mutex_t *m) { return pthread_mutex_destroy(m); }
static inline int __gthread_mutex_lock(__gthread_mutex_t *m) { return pthread_mutex_lock(m); }
static inline int __gthread_mutex_trylock(__gthread_mutex_t *m) { return pthread_mutex_trylock(m); }
static inline int __gthread_mutex_unlock(__gthread_mutex_t *m) { return pthread_mutex_unlock(m); }
static inline int __gthread_recursive_mutex_init_function(__gthread_recursive_mutex_t *m) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    return pthread_mutex_init(m, &a);
}
static inline int __gthread_recursive_mutex_destroy(__gthread_recursive_mutex_t *m) { return pthread_mutex_destroy(m); }
static inline int __gthread_recursive_mutex_lock(__gthread_recursive_mutex_t *m) { return pthread_mutex_lock(m); }
static inline int __gthread_recursive_mutex_trylock(__gthread_recursive_mutex_t *m) { return pthread_mutex_trylock(m); }
static inline int __gthread_recursive_mutex_unlock(__gthread_recursive_mutex_t *m) { return pthread_mutex_unlock(m); }
static inline void __gthread_cond_init_function(__gthread_cond_t *c) { pthread_cond_init(c, 0); }
static inline int __gthread_cond_destroy(__gthread_cond_t *c) { return pthread_cond_destroy(c); }
static inline int __gthread_cond_wait(__gthread_cond_t *c, __gthread_mutex_t *m) { return pthread_cond_wait(c, m); }
static inline int __gthread_cond_wait_recursive(__gthread_cond_t *c, __gthread_recursive_mutex_t *m) { return pthread_cond_wait(c, m); }
static inline int __gthread_cond_signal(__gthread_cond_t *c) { return pthread_cond_signal(c); }
static inline int __gthread_cond_broadcast(__gthread_cond_t *c) { return pthread_cond_broadcast(c); }
#endif
