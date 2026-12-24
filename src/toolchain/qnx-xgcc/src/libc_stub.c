/* libc stub: only gives the linker the names; the car's real /boot/lib/libc.so.3 is used at run time. */
#define F(n) void n(void) {}
F(_init_libc) F(_preinit_array) F(_init_array) F(_fini_array) F(atexit) F(exit)
F(printf) F(snprintf) F(puts) F(open) F(read) F(write) F(close) F(usleep) F(clock_gettime)
F(malloc) F(free) F(strcmp) F(strlen) F(memset) F(memcpy) F(dlopen) F(dlsym) F(dlerror) F(getpid)
F(calloc) F(getenv) F(strtoul) F(fflush) F(mkfifo) F(unlink) F(pthread_create) F(pthread_detach)
F(mmap64)
