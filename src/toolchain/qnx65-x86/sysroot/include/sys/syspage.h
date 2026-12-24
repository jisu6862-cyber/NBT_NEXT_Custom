/* sys/syspage.h - written for this environment, not from the SDP */
#ifndef QNXINC_SYS_SYSPAGE_H
#define QNXINC_SYS_SYSPAGE_H
#include "qnx_libc.h"
/* Only what hq_resample.h asks: may SSE be used. The answer comes from the CPU itself (CPUID), not from QNX's system
   page. QNX on the NBT saves the SSE registers (BMW's HmiMain3D uses them). */
#define X86_CPU_SIMD 1u
#define X86_CPU_FXSR 2u
struct qnx65_cpuinfo { unsigned flags; };
static inline const struct qnx65_cpuinfo *qnx65_cpuinfo(void)
{
    static struct qnx65_cpuinfo c;
    unsigned a = 1, b, x, d;
    __asm__ volatile("cpuid" : "+a"(a), "=b"(b), "=c"(x), "=d"(d));
    c.flags = ((d >> 25) & 1 ? X86_CPU_SIMD : 0) | ((d >> 24) & 1 ? X86_CPU_FXSR : 0);
    return &c;
}
#define SYSPAGE_ENTRY(e) qnx65_##e()
#endif
