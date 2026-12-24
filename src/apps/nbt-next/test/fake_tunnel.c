/* A stand-in for the MOST tunnel (tunnel.h) for tests on the PC and in the emulator (2026-12-18): answers as this car
 * did. Fault codes: the car's read of 2026-12-18 13:21 KST (only the 4 entries with failed/pending/confirmed bits, plus
 * KOMBI's not-tested ones, which the reader must leave out). DDE values: what nbt_diag read 2026-12-15 (soot 17.6 g,
 * 536 km since the last regeneration, regeneration asked = 6). FAKE_NO_LINK=1 plays a car without MOST. Clearing empties
 * the lists, as a real clear of stored codes would. */
#include "../reader/tunnel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned g_def[16], g_deflen[16], g_defs, g_reads;   /* F303's define; FAKE_STEAL=n: another tester redefines it after n reads */
static int g_cleared;
static const unsigned char kAnswering[] = {0x12, 0x18, 0x29, 0x30, 0x40, 0x60, 0x63, 0x10, 0x72, 0x78, 0x01, 0x1C};
static int answers(unsigned unit)
{
    unsigned i;
    for (i = 0; i < sizeof(kAnswering); ++i) if (kAnswering[i] == unit) return 1;
    return 0;
}
int tunnel_open(int wait_ms) { (void)wait_ms; return getenv("FAKE_NO_LINK") ? T_LINK : 0; }
unsigned tunnel_reason(void) { return 0; }
/* 12-23, the regeneration request: FAKE_BB (44BB), FAKE_LOCK, FAKE_COOL (°C), FAKE_RPM, FAKE_KMH, FAKE_DTC=57 (245700),
 * FAKE_BLOCK=refuse|other, FAKE_WRITE=refuse|silent, FAKE_STUCK (467E bit 1 always set). An accepted request: 44BB 6, after 4 readings the burn
 * (467E bit 1, 44BB 4, 610 °C), after 10 it is done (km from 0). Every write goes to /tmp/writes, right or WRONG. */
static int env(const char* n, int other)
{
    const char* e = getenv(n);
#ifdef FAKE_DEMO   /* the emulator: a warm idling engine that asks for nothing, so the request can be tried */
    if (!e && !strcmp(n, "FAKE_BB")) return 0;
    if (!e && !strcmp(n, "FAKE_COOL")) return 88;
    if (!e && !strcmp(n, "FAKE_RPM")) return 780;
#endif
    return e ? atoi(e) : other;
}
static int g_asked, g_after;
static int phase(void) { return !g_asked ? 0 : g_after < 4 ? 1 : g_after < 10 ? 2 : 3; }
static unsigned dde_value(unsigned num)
{
    const int p = phase();
    if (num == 0x461B) return (unsigned)(env("FAKE_COOL", 50) + 100) * 100;
    if (num == 0x44BB) return p == 1 ? 6 : p == 2 ? 4 : p == 3 ? 0 : (unsigned)env("FAKE_BB", 6);
    if (num == 0x44C2) return (unsigned)env("FAKE_LOCK", 0);
    if (num == 0x467E) return p == 2 || env("FAKE_STUCK", 0) ? 0x12 : 0x10;
    if (num == 0x44EF && p == 2) return 21099;   /* 610 °C */
    if (num == 0x44BC && (p == 1 || p == 2)) return 20000;
    if (num == 0x44BF && p == 3) return 100;
    if (num == 0x44B8) return 321;
    if (num == 0x44BE && getenv("FAKE_SOOT")) return (unsigned)env("FAKE_SOOT", 0);
    switch (num) {
    case 0x461B: return 15000;    /* coolant 50 °C, as service 01 */
    case 0x44BE: return 1153;     /* soot 17.6 g */
    case 0x44BD: return 786;      /* ash 12.0 g */
    case 0x44BF: return 536000;   /* 536 km */
    case 0x44C7: return 612;
    case 0x44EF: return 9431;     /* 245 °C */
    case 0x44F8: return 22107;    /* 12 hPa */
    case 0x44BB: return 6;        /* asked */
    case 0x44BC: return 4030;     /* 40.3 l since the last one */
    case 0x44C1: return 1770;     /* calculated soot 17.7 g */
    case 0x44C2: return 0;        /* no lock */
    case 0x44C0: return 0;
    case 0x44B7: return 45000;    /* 750 min of engine time */
    case 0x44D1: return 120000000; case 0x44D2: return 119388000; case 0x44D3: return 118790000;
    case 0x44D4: return 118150000; case 0x44D5: return 117560000;   /* odometer at the last 5, in m */
    }
    return 0;
}
int tunnel_ask(unsigned unit, const unsigned char* q, unsigned n, unsigned char* a, unsigned cap, int wait_ms)
{
    static const unsigned char kombi[] = {0x59, 0x02, 0xFF, 0xE1, 0x14, 0x9E, 0x2F, 0xE1, 0x2C, 0x20, 0x2F, 0xB7, 0xF6, 0x07, 0x50};
    static const unsigned char nbt[] = {0x59, 0x02, 0xFF, 0xB7, 0xF8, 0xE5, 0x0F, 0xE1, 0xC4, 0x48, 0x0C};
    unsigned char b[64];
    unsigned len = 0;
    (void)cap;
    if (unit == 0x12 && q[0] == 0x2E) {
        static const unsigned char head[6] = {0x2E, 0x5F, 0xB4, 0x04, 0x06, 0x05};
        unsigned i, bad = n != 100 || memcmp(q, head, 6) != 0 || q[48] != 0x4E || q[49] != 0x20;
        FILE* f = fopen("/tmp/writes", "a");
        for (i = 6; i < n; ++i) if (i != 48 && i != 49 && q[i]) bad = 1;
        if (f) { fprintf(f, "%s %u bytes\n", bad ? "WRONG" : "right", n); fclose(f); }
        if (getenv("FAKE_WRITE") && !strcmp(getenv("FAKE_WRITE"), "silent")) return T_TIMEOUT;
        if (getenv("FAKE_WRITE")) { a[0] = 0x7F; a[1] = 0x2E; a[2] = 0x22; return 3; }
        g_asked = 1;
        memcpy(a, head, 3); a[0] = 0x6E;
        return 3;
    }
    if (unit == 0x12 && q[0] == 0x22 && q[1] == 0x5F && q[2] == 0xB4) {
        const unsigned at = 120000000 + (getenv("FAKE_BLOCK") && !strcmp(getenv("FAKE_BLOCK"), "other") ? 5000000 : 0);
        if (getenv("FAKE_BLOCK") && !strcmp(getenv("FAKE_BLOCK"), "refuse")) { a[0] = 0x7F; a[1] = 0x22; a[2] = 0x31; return 3; }
        memset(a, 0, 100);
        a[0] = 0x62; a[1] = 0x5F; a[2] = 0xB4; a[3] = 0x04;
        a[12] = (unsigned char)(at >> 24); a[13] = (unsigned char)(at >> 16); a[14] = (unsigned char)(at >> 8); a[15] = (unsigned char)at;
        a[48] = 4030 >> 8; a[49] = 4030 & 255; a[50] = 321 >> 8; a[51] = 321 & 255;
        return 100;
    }
    if (unit == 0x12 && q[0] == 0x19 && getenv("FAKE_DTC")) {
        a[0] = 0x59; a[1] = 2; a[2] = 0xFF; a[3] = 0x24; a[4] = (unsigned char)strtoul(getenv("FAKE_DTC"), 0, 16); a[5] = 0; a[6] = 0x08;
        return 7;
    }
    usleep(getenv("FAKE_FAST") ? 1000 : 40000);
    if (!answers(unit) && getenv("FAKE_SLOW")) { sleep(2); return T_TIMEOUT; }   /* like the car: about 1 to 3 s a silent unit */
    if (!answers(unit)) { usleep(getenv("FAKE_FAST") ? 1000 : (useconds_t)wait_ms * 1000 / 4); return T_TIMEOUT; }
    if (q[0] == 0x3E) { b[0] = 0x7E; b[1] = 0; len = 2; }
    else if (q[0] == 0x19) {
        const unsigned char* src = unit == 0x60 ? kombi : unit == 0x63 ? nbt : 0;
        if (!src || g_cleared) { b[0] = 0x59; b[1] = 0x02; b[2] = 0xFF; len = 3; }
        else { len = unit == 0x60 ? sizeof(kombi) : sizeof(nbt); memcpy(a, src, len); return (int)len; }
    } else if (q[0] == 0x14) { g_cleared = 1; b[0] = 0x54; len = 1; }
    else if (q[0] == 0x01 && unit == 0x12) {
        b[0] = 0x41; b[1] = q[1];
        /* the car's lists 12-22: 01-20, 21-40, 41-60 (no 60: nothing above) */
        if (q[1] == 0x00) { b[2] = 0x98; b[3] = 0x3B; b[4] = 0xA0; b[5] = 0x13; len = 6; }
        else if (q[1] == 0x20) { b[2] = 0xB0; b[3] = 0x19; b[4] = 0xA0; b[5] = 0x11; len = 6; }
        else if (q[1] == 0x40) { b[2] = 0xCC; b[3] = 0xD0; b[4] = 0x00; b[5] = 0x00; len = 6; }
        else if (q[1] == 0x05) { b[2] = (unsigned char)(env("FAKE_COOL", 50) + 40); len = 3; }
        else if (q[1] == 0x0F) { b[2] = 0x63; len = 3; }
        else if (q[1] == 0x46) { b[2] = 0x2E; len = 3; }
        else if (q[1] == 0x3C) { b[2] = 0x04; b[3] = 0xA1; len = 4; }
        else if (q[1] == 0x0B) { b[2] = 0x67; len = 3; }
        else if (q[1] == 0x33) { b[2] = 0x66; len = 3; }
        else if (q[1] == 0x42) { b[2] = 0x2F; b[3] = 0x80; len = 4; }
        else if (q[1] == 0x49) { b[2] = 0x25; len = 3; }
        else if (q[1] == 0x2C) { b[2] = 0x00; len = 3; }
        else if (q[1] == 0x0C) { b[2] = (unsigned char)(env("FAKE_RPM", 0) * 4 >> 8); b[3] = (unsigned char)(env("FAKE_RPM", 0) * 4); len = 4; }
        else if (q[1] == 0x0D) { b[2] = (unsigned char)env("FAKE_KMH", 0); len = 3; }
        else if (q[1] == 0x04) { b[2] = 0; len = 3; }
        else { b[0] = 0x7F; b[1] = 0x01; b[2] = 0x31; len = 3; }
    } else if (q[0] == 0x2C && unit == 0x12) {
        unsigned k;
        if (q[1] == 0x03) g_defs = 0;
        if (q[1] == 0x01 && getenv("FAKE_REFUSE")) {   /* FAKE_REFUSE=44C0,44D1: numbers this engine does not know */
            for (k = 4; k + 4 <= n; k += 4) {
                char id[8];
                snprintf(id, sizeof id, "%02X%02X", q[k], q[k + 1]);
                if (strstr(getenv("FAKE_REFUSE"), id)) { b[0] = 0x7F; b[1] = 0x2C; b[2] = 0x31; memcpy(a, b, 3); return 3; }
            }
        }
        if (q[1] == 0x01) for (k = 4; k + 4 <= n && g_defs < 16; k += 4) { g_def[g_defs] = (unsigned)q[k] << 8 | q[k + 1]; g_deflen[g_defs++] = q[k + 3]; }
        b[0] = 0x6C; b[1] = q[1]; len = 2;
    } else if (q[0] == 0x22 && unit == 0x12 && q[1] == 0xF3 && q[2] == 0x03) {
        unsigned i, k;
        if (getenv("FAKE_STEAL") && ++g_reads == (unsigned)atoi(getenv("FAKE_STEAL"))) { g_defs = 1; g_def[0] = 0x4841; g_deflen[0] = 2; }
        if (!g_defs) { b[0] = 0x7F; b[1] = 0x22; b[2] = 0x31; len = 3; memcpy(a, b, len); return (int)len; }
        if (g_asked) ++g_after;
        b[0] = 0x62; b[1] = 0xF3; b[2] = 0x03; len = 3;
        for (k = 0; k < g_defs; ++k) {
            const unsigned v = dde_value(g_def[k]);
            for (i = 0; i < g_deflen[k]; ++i) b[len++] = (unsigned char)(v >> 8 * (g_deflen[k] - 1 - i));
        }
    } else if (q[0] == 0x22 && unit == 0x29 && q[1] == 0xDB && q[2] == 0xE4) {   /* wheel speeds, car 12-22 in P */
        static const unsigned char w[] = {0x62, 0xDB, 0xE4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 3, 0, 0x64, 0x64, 0x64, 0x64};
        memcpy(a, w, sizeof(w));
        return (int)sizeof(w);
    } else if (q[0] == 0x22 && unit == 0x18 && q[1] == 0xDA && q[2] == 0x27) {
        static const unsigned char s[] = {0x62, 0xDA, 0x27, 0, 1, 0, 0, 0, 0};
        memcpy(a, s, sizeof(s));
        return (int)sizeof(s);
    } else if (q[0] == 0x22 && unit == 0x18 && q[1] == 0x44 && q[2] == 0x23) {
        static const unsigned char s[] = {0x62, 0x44, 0x23, 0, 0};
        memcpy(a, s, sizeof(s));
        return (int)sizeof(s);
    } else if (q[0] == 0x22) { b[0] = 0x7F; b[1] = 0x22; b[2] = 0x31; len = 3; }
    else { b[0] = 0x7F; b[1] = q[0]; b[2] = 0x11; len = 3; }
    memcpy(a, b, len);
    return (int)len;
}
