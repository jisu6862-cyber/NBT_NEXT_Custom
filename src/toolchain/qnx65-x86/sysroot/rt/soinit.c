/* library start/end: QNX's own compiler runs constructors through DT_INIT, so ours do too (the linker script keeps
   them in .qnx_ctors instead of .init_array, which the 6.5 loader may or may not run) */
typedef void (*fn)(void);
extern fn __qnx_ctors_start[], __qnx_ctors_end[];
extern void *__dso_handle __attribute__((weak, visibility("hidden")));
extern void __cxa_finalize(void *);
__attribute__((visibility("hidden"))) void __qnx_so_init(void) { fn *f; for (f = __qnx_ctors_start; f < __qnx_ctors_end; ++f) (*f)(); }
__attribute__((visibility("hidden"))) void __qnx_so_fini(void) { if (&__dso_handle) __cxa_finalize(&__dso_handle); }