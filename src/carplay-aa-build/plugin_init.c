/* plugin_init.c: what QNX's start files do for a shared library (we link without them): run the plugin's constructors
 * when it is loaded, its exit functions when it goes. plugin.sh puts the constructor list into the section nbt_ctors. */
typedef void (*fn)(void);
extern fn __start_nbt_ctors[] __attribute__((visibility("hidden")));
extern fn __stop_nbt_ctors[] __attribute__((visibility("hidden")));
extern void __cxa_finalize(void*);
__attribute__((visibility("hidden"))) void* __dso_handle = &__dso_handle;
__attribute__((visibility("hidden"))) void nbt_plugin_init(void)
{
    static int done;
    fn* f;
    if (done)
        return;
    done = 1;
    for (f = __start_nbt_ctors; f < __stop_nbt_ctors; ++f)
        if (*f && *f != (fn)-1)
            (*f)();
}
__attribute__((visibility("hidden"))) void nbt_plugin_fini(void) { __cxa_finalize(&__dso_handle); }
