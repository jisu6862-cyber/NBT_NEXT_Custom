/* assert.h - QNX libc's __assert(expr, file, line, func) */
#include "qnx_libc.h"
#undef assert
#ifdef __cplusplus
extern "C" void __assert(const char *, const char *, int, const char *);
#else
void __assert(const char *, const char *, int, const char *);
#endif
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
#define assert(e) ((e) ? (void)0 : __assert(#e, __FILE__, __LINE__, __func__))
#endif
