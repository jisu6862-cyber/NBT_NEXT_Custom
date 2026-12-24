// cxxrt.cpp - the little C++ runtime the HUD program needs, on top of the car's C library (no libstdc++ / libsupc++).
// Built with -fno-exceptions -fno-rtti -fno-threadsafe-statics: allocation, pure virtual, the libstdc++ throw hooks
// (which abort here: the HUD code never throws), and __dso_handle for __cxa_atexit (the car's libc has that).
#include <stdlib.h>
#include <stdio.h>
#include <new>

extern "C" {
void* __dso_handle = &__dso_handle;
// the car's libc has no popen/pclose: nav_core's last watch method then just reports a failure
FILE* popen(const char*, const char*) { return NULL; }
int pclose(FILE*) { return -1; }
void __cxa_pure_virtual() { fputs("qnx65: pure virtual call\n", stderr); abort(); }
}

static void die(const char* what) {
    fprintf(stderr, "qnx65: fatal C++ error: %s\n", what);
    fflush(stderr);
    abort();
}

void* operator new(size_t n) { void* p = malloc(n ? n : 1); if (!p) die("out of memory"); return p; }
void* operator new[](size_t n) { return operator new(n); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return malloc(n ? n : 1); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return malloc(n ? n : 1); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { free(p); }

namespace std {
const nothrow_t nothrow{};
void __throw_bad_alloc() { die("bad_alloc"); }
void __throw_bad_array_new_length() { die("bad_array_new_length"); }
void __throw_length_error(const char* s) { die(s); }
void __throw_logic_error(const char* s) { die(s); }
void __throw_out_of_range(const char* s) { die(s); }
void __throw_out_of_range_fmt(const char* s, ...) { die(s); }
void __throw_invalid_argument(const char* s) { die(s); }
void __throw_bad_function_call() { die("bad_function_call"); }
void __glibcxx_assert_fail(const char* file, int line, const char* func, const char* cond) noexcept {
    fprintf(stderr, "qnx65: assertion %s failed in %s (%s:%d)\n", cond, func, file, line);
    abort();
}
}

// shared_ptr without RTTI: libstdc++ asks this after its own address comparison failed
namespace std { class type_info; void __throw_bad_weak_ptr() { die("bad_weak_ptr"); } }
extern "C" bool qnx65_sp_eq(const std::type_info&) __asm__("_ZNSt19_Sp_make_shared_tag5_S_eqERKSt9type_info");
extern "C" bool qnx65_sp_eq(const std::type_info&) { return false; }
