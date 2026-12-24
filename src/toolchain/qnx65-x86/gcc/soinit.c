/* start/end of a library: run what the linker script qnx-so.ld collected */
typedef void (*fn)(void);
extern fn __qnx_ctors_start[] __attribute__((visibility("hidden"))), __qnx_ctors_end[] __attribute__((visibility("hidden")));
extern fn __qnx_dtors_start[] __attribute__((visibility("hidden"))), __qnx_dtors_end[] __attribute__((visibility("hidden")));
__attribute__((visibility("hidden"))) void __qnx_so_init(void) { fn *f; for (f = __qnx_ctors_start; f < __qnx_ctors_end; ++f) (*f)(); }
__attribute__((visibility("hidden"))) void __qnx_so_fini(void) { fn *f; for (f = __qnx_dtors_end; f > __qnx_dtors_start; ) (*--f)(); }
