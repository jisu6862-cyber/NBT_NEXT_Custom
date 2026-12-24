/* shmtail: READ-ONLY logger of the Korean stock navigation's (apnnavk) MOST telegram rings in /dev/shmem.
   Maps the shared memory with PROT_READ only (never writes), polls it and prints every new telegram once.

   Ring layout (found 2026-12-08): u32 next_slot, u32 ?, u32 ?, u32 data_capacity, u32 write_pos, then 1024 x
   {u32 offset, u32 length} index slots, then the data area at 0x2014. A telegram: u32 1, u32 seq, u16 addr (dst for
   the send ring, src for the receive ring), u8 fblock, u8 inst, u16 fkt, u8 op, 3 bytes ?, u16 len, payload.

   usage: shmtail [send|recv] [seconds] [addr-filter-hex] [fblock-filter-hex]
          shmtail send 600 0101 82   > /fs/ram3/stockhud.txt      (stock HUD drawing commands only)
   output: <ms since start> <seq> <addr> <fblock>/<inst> <fkt> op <op> len <n> : <hex of the whole telegram> */
#include "qnx.h"

static unsigned rd32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static unsigned rd16(const unsigned char *p) { return p[0] | p[1] << 8; }
static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

int main(int argc, char **argv)
{
    const char *which = argc > 1 ? argv[1] : "send";
    long secs = argc > 2 ? (long)strtoul(argv[2], 0, 10) : 60;
    unsigned faddr = argc > 3 ? (unsigned)strtoul(argv[3], 0, 16) : 0xFFFFFFFFu;
    unsigned ffb = argc > 4 ? (unsigned)strtoul(argv[4], 0, 16) : 0xFFFFFFFFu;
    const char *path = strcmp(which, "recv") == 0 ? "/dev/shmem/APN_Shm_MostTelRecv" : "/dev/shmem/APN_Shm_MostTelSend";
    unsigned size = strcmp(which, "recv") == 0 ? 0x22014u : 0x82014u;
    const unsigned char *m;
    unsigned lastSeq = 0, cap;
    int fd, first = 1;
    long t0 = now_ms(), shown = 0, missed = 0;

    fd = open(path, O_RDONLY);
    if (fd < 0) { printf("open %s failed\n", path); return 2; }
    m = (const unsigned char *)mmap(0, size, PROT_READ, MAP_SHARED, fd, 0);
    if (m == (const unsigned char *)MAP_FAILED) { printf("mmap failed\n"); return 2; }
    cap = rd32(m + 12);
    printf("# shmtail %s size 0x%x capacity 0x%x filter addr %x fblock %x, %ld s\n", path, size, cap, faddr, ffb, secs);
    fflush(0);
    while (now_ms() - t0 < secs * 1000) {
        /* collect the slots newer than lastSeq, oldest first (1024 slots: simple selection, few new per round) */
        unsigned best, bestK, k, round = 0;
        for (;;) {
            best = 0xFFFFFFFFu; bestK = 0;
            for (k = 0; k < 1024; ++k) {
                unsigned o = rd32(m + 20 + 8 * k), l = rd32(m + 24 + 8 * k), s;
                if (l < 20 || l > 4096 || o + l > cap) continue;
                s = rd32(m + 0x2014 + o + 4);
                if ((first || s > lastSeq) && s < best) best = s, bestK = k;
            }
            if (best == 0xFFFFFFFFu) break;
            if (first) { lastSeq = best - 1; first = 0; }
            if (best != lastSeq + 1) missed += (long)(best - lastSeq - 1);
            {
                unsigned o = rd32(m + 20 + 8 * bestK), l = rd32(m + 24 + 8 * bestK), i;
                const unsigned char *t = m + 0x2014 + o;
                unsigned addr = rd16(t + 8), fb = t[10];
                if ((faddr == 0xFFFFFFFFu || addr == faddr) && (ffb == 0xFFFFFFFFu || fb == ffb)) {
                    printf("%ld %u %04X %02X/%02X %03X op %X len %u :", now_ms() - t0, best, addr, fb, t[11],
                           rd16(t + 12), t[14], l >= 20 ? rd16(t + 18) : 0);
                    for (i = 0; i < l; ++i) printf(" %02x", t[i]);
                    printf("\n");
                    ++shown;
                }
            }
            lastSeq = best;
            if (++round > 2048) break;
        }
        fflush(0);
        usleep(20000);
    }
    printf("# end: %ld shown, %ld missed (ring overrun)\n", shown, missed);
    return 0;
}
