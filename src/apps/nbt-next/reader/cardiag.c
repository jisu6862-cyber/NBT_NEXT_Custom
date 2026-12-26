/* cardiag - the programs behind the myNBT-style pages "DPF" and "Fault codes" (user 2026-12-18). Own code: the diagnosis
 * of our nbt_diag (idrive-diag, 2026-12-15/16), with the car reached the way myNBT's readers reach it, through the head
 * unit's MOST diagnostic tunnel (tunnel.h), not HSFZ over the OBD cable's Ethernet (which is only there while a cable is in).
 *
 * The same program under two names, started by the page once per visit:
 *   nbt_dpf     the particulate filter's values, about every 2 s, while the page asks  -> RAM_DPF
 *   nbt_codes   every unit's fault codes once, then again or clearing when the page asks -> RAM_CODES
 *   nbt_gauges  nf-gauges' items, once per visit and on the page's read-again button (12-22) -> RAM_GAUGES
 * The page asks by rewriting its want file every second: "<monotonic ms> <command> <number>"; the program stops when the
 * file is older than 5 s (page left). By hand: nbt_dpf --once | nbt_codes --once | cardiag raw 12 22F190 (prints only).
 *
 * What it can send at all is the list in allowed(): 3E 00, 19 02, 22, 2C 03 / 01 for F303, OBD 01, and 14 FF FF FF for
 * clearing, which only runs with engine off (rpm 0, speed 0 from the engine itself) and P, after the codes are saved.
 * No routines, no sessions. The one write (12-23, user: the regeneration request matters most) is regen_block() below, sent
 * only by a confirmed press on the DPF page and only when regen_refused() finds nothing against it. */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "tunnel.h"

#define ECU_ENGINE 0x12
typedef unsigned char u8;

static const char* HOME = "/var/opt/hmi/data/rw/Plugins/FaultCodes";   /* history/ of the codes saved before clearing */
static const char* GEAR = "/fs/ram3/nbt-aa-gear";   /* written by the Android Auto plugin (valinet / PR 73): {"gear":3} = P here */
static const char* LOCK = "/fs/ram3/boost-and-torque-reader.lock";   /* the one lock every myNBT reader takes: one tunnel user */
#define RAM_DPF "/fs/ram3/cardiag-dpf"
#define RAM_DPF_WANT "/fs/ram3/cardiag-dpf-want"
#define RAM_CODES "/fs/ram3/cardiag-codes"
#define RAM_CODES_WANT "/fs/ram3/cardiag-codes-want"
static const char* DPF_HOME_DIR = "/var/opt/hmi/data/rw/Plugins/DpfStatus";   /* regen-log.txt: every request and its answer */
#define RAM_REGEN "/fs/ram3/cardiag-regen"          /* the last request, for the next visit of the page */
#define RAM_MODE_LOW "/fs/ram3/cardiag-mode-low"    /* 467E bit 1 was seen at 0 since the head unit started */
static int g_clearing, g_requesting, g_once;

static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static void say(const char* f, ...)   /* the log: the page puts our stdout into its reader log */
{
    va_list a;
    const long long t = ms();
    printf("%lld.%03lld ", t / 1000, t % 1000);
    va_start(a, f);
    vprintf(f, a);
    va_end(a);
    printf("\n");
    fflush(stdout);
}
static int read_small(const char* path, char* b, int size)
{
    const int fd = open(path, O_RDONLY);
    int n;
    if (fd < 0) return -1;
    n = read(fd, b, size - 1);
    close(fd);
    if (n < 0) return -1;
    b[n] = 0;
    return n;
}
/* a record for the page, written whole (tmp + rename) */
static struct { char b[4096]; unsigned n; } g_rec;
static void rec(const char* f, ...)
{
    va_list a;
    int r;
    va_start(a, f);
    r = vsnprintf(g_rec.b + g_rec.n, sizeof(g_rec.b) - g_rec.n, f, a);
    va_end(a);
    if (r > 0 && g_rec.n + (unsigned)r < sizeof(g_rec.b)) g_rec.n += (unsigned)r;
}
static void rec_write(const char* path)
{
    char t[80];
    int fd;
    snprintf(t, sizeof(t), "%s.new", path);
    fd = open(t, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        const int ok = write(fd, g_rec.b, g_rec.n) == (ssize_t)g_rec.n;
        close(fd);
        if (ok) rename(t, path); else unlink(t);
    }
    if (g_once) fwrite(g_rec.b, 1, g_rec.n, stdout);
    g_rec.n = 0;
}
/* a sign of life for the page (apps/cardiag/link.hpp), at most once a second */
static const char* g_alive;
static void alive(void)
{
    static long long last;
    char b[32];
    int fd, n;
    if (!g_alive || ms() - last < 1000) return;
    last = ms();
    n = snprintf(b, sizeof(b), "%lld\n", last);
    if ((fd = open(g_alive, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { if (write(fd, b, n) != n) {} close(fd); }
}
/* what the page wants: 1 = fresh, with command and number; 0 = gone or old */
static int want(const char* path, char* cmd, unsigned* number)
{
    char b[64], c[16];
    long long at;
    unsigned n = 0;
    alive();
    if (g_once) { strcpy(cmd, "read"); *number = 0; return 1; }
    if (read_small(path, b, sizeof(b)) <= 0 || sscanf(b, "%lld %15s %u", &at, c, &n) < 1) return 0;
    if (at > ms() + 1000) return 0;
    if (!strcmp(c, "hold")) {   /* the DPF page's own window is in front (user 12-24): go on without news of the page, 30 s
                                 * at most, and not when the fault-code page wants the tunnel */
        char o[64];
        long long other;
        if (ms() - at > 30000) return 0;
        if (read_small(RAM_CODES_WANT, o, sizeof(o)) > 0 && sscanf(o, "%lld", &other) == 1 && ms() - other < 5000) return 0;
        strcpy(c, "read");
    } else if (ms() - at > 5000) return 0;
    strcpy(cmd, c[0] ? c : "read");
    *number = n;
    return 1;
}

/* the page writes its want file a moment after it starts us */
static int want_soon(const char* path, char* cmd, unsigned* number)
{
    int i;
    for (i = 0; i < 20; ++i) {
        if (want(path, cmd, number)) return 1;
        usleep(250000);
    }
    return 0;
}

/* ---- requests --------------------------------------------------------------------------------------------------------- */
enum { E_TIMEOUT = T_TIMEOUT, E_CLOSED = T_LINK, E_NOWAY = T_REFUSED, E_FORBIDDEN = -6 };
static const u8 kPresent[2] = {0x3E, 0x00};
/* "Request regeneration": WriteDataByIdentifier 5FB4, the engine unit's particulate filter block (ABGLEICH_CSF_PROG with
 * EEPROM;QFL;200). Sets QFL, the fuel burnt since the last regeneration, to 200.00 l; the engine then asks for a
 * regeneration itself and runs it while driving. Sources, which agree byte for byte: Hubert-Rybak/bmw-apps
 * apps/hr_diesel/force.js (MIT; its DDE 7 block, as BimmerLink 2.38 sends it), and the public SGBD reference of
 * d72n47a0 (N47TU / N57TU, DDE 7.21 / 7.01 / 7.41, F0x-F3x): table CSF 5FB4, 96 bytes, long 04; CSF_SERVICEFALL
 * EEPROM = 6; CSF_WERTE NUMID position 4, QFL position 48, 2 bytes, 0.01 l, ABID 05. */
#define REGEN_LEN 100
static void regen_block(u8* q)
{
    memset(q, 0, REGEN_LEN);
    q[0] = 0x2E; q[1] = 0x5F; q[2] = 0xB4; q[3] = 0x04;
    q[4] = 0x06; q[5] = 0x05;      /* NUMID: case 6 (single EEPROM value), value 05 (QFL) */
    q[48] = 0x4E; q[49] = 0x20;    /* 20000 x 0.01 l */
}
/* the only requests this program sends */
static int allowed(const u8* q, unsigned n)
{
    if (g_requesting && n == REGEN_LEN) {
        u8 b[REGEN_LEN];
        regen_block(b);
        return !memcmp(q, b, REGEN_LEN);
    }
    if (n == 2 && q[0] == 0x3E && q[1] == 0x00) return 1;
    if (n == 3 && q[0] == 0x19 && q[1] == 0x02) return 1;
    if (n == 3 && q[0] == 0x22) return 1;
    /* 2C 03 F303, 2C 01 F303 <number> 01 <1..4 bytes>: which value the engine unit shows under the scratch number F303 */
    if (n == 4 && q[0] == 0x2C && q[1] == 0x03 && q[2] == 0xF3 && q[3] == 0x03) return 1;
    /* ... with 1 to 16 values in one request (each: number, position 1, 1..4 bytes) */
    if (n >= 8 && n <= 68 && n % 4 == 0 && q[0] == 0x2C && q[1] == 0x01 && q[2] == 0xF3 && q[3] == 0x03) {
        unsigned k;
        for (k = 4; k < n; k += 4) if (q[k + 2] != 1 || q[k + 3] < 1 || q[k + 3] > 4) return 0;
        return 1;
    }
    if (n == 2 && q[0] == 0x01) return 1;
    return g_clearing && n == 4 && q[0] == 0x14 && q[1] == 0xFF && q[2] == 0xFF && q[3] == 0xFF;
}
static int ask(unsigned ecu, const u8* q, unsigned n, u8* a, unsigned cap, int t)
{
    int r;
    if (!allowed(q, n)) return E_FORBIDDEN;
    alive();
    r = tunnel_ask(ecu, q, n, a, cap, t);
    if (r == E_NOWAY) say("unit %02X: head unit refused the tunnel (7F 31 %02X)", ecu, tunnel_reason());
    return r;
}
static int connect_car(void)
{
    const int r = tunnel_open(8000);
    say(r == 0 ? "MOST tunnel ready" : r == T_LINK ? "MOST link did not come up" : "no diagnostic tunnel in the MOST registry");
    return r;
}

/* ---- live values: OBD service 01 at the engine (J1979), and the diesel's own values under F303 ---------------------- */
static u8 g_have[32];
static int g_pids = -1;
static int pid(unsigned p, u8* d, unsigned cap)   /* the data bytes, or < 0 */
{
    u8 q[2], a[64];
    int r;
    q[0] = 1; q[1] = (u8)p;
    r = ask(ECU_ENGINE, q, 2, a, sizeof(a), 1000);
    if (r == E_CLOSED) return r;
    if (r <= 2 || a[0] != 0x41 || a[1] != (u8)p) return -1;
    r -= 2;
    if ((unsigned)r > cap) r = (int)cap;
    memcpy(d, a + 2, (unsigned)r);
    return r;
}
static int have(unsigned p) { return g_have[p >> 3] >> (p & 7) & 1; }
static int find_pids(void)
{
    unsigned base, i;
    u8 d[8];
    memset(g_have, 0, sizeof(g_have));
    for (base = 0; base < 0xE0; base += 0x20) {
        if (pid(base, d, 8) < 4) break;
        for (i = 0; i < 32; ++i)
            if (d[i / 8] >> (7 - i % 8) & 1) g_have[(base + 1 + i) >> 3] |= (u8)(1 << ((base + 1 + i) & 7));
        if (!have(base + 0x20)) break;
    }
    for (i = 0; i < sizeof(g_have); ++i) if (g_have[i]) return g_pids = 1;
    return g_pids = 0;
}
static int val16(unsigned p, double mul, double add, double* out)
{
    u8 d[8];
    if (g_pids < 0) find_pids();
    if (!have(p) || pid(p, d, 8) < 2) return 0;
    *out = (d[0] * 256 + d[1]) * mul + add;
    return 1;
}
static int val8(unsigned p, double mul, double add, double* out)
{
    u8 d[8];
    if (g_pids < 0) find_pids();
    if (!have(p) || pid(p, d, 8) < 1) return 0;
    *out = d[0] * mul + add;
    return 1;
}
/* The diesel's own values (DDE7, N57 / N47): numbers and scales from FreZZZeR's nbtevo-diag (Apache-2.0), signals.py, as
 * in nbt_diag; compared in this car 2026-12-15. The engine gives them under the scratch number F303. Used only when its
 * coolant temperature agrees with service 01's, so another engine's numbers are not shown as these. */
static int g_dde = -1;   /* -1 not checked yet, 1 this engine's numbers, 0 they do not match */

/* ---- the DPF page ------------------------------------------------------------------------------------------------------
 * record line 3 (12-23): "R <number> <phase> <reason> <minutes since it was sent>", see the regeneration request below
 * record line 1: "P1 <seq> <state> <soot 0.1 g> <ash 0.1 g> <km since regen> <avg interval km> <exhaust °C> <diff 0.1 hPa>
 *                 <regen> <coolant °C> <rpm> <fuel since regen 0.1 l> <calculated soot 0.1 g> <lock> <interrupted>
 *                 <engine minutes since regen> <active 0/1>"   x = not known (rpm is no longer asked: always x)
 *        line 2: "H <odometer km at the last 5 regenerations, newest first>"
 * state: 0 connecting, 1 values, 2 no MOST link, 3 no tunnel, 4 the engine does not answer, 5 not this engine's values
 * regen (44BB as nbt_diag / sas46): 0 not needed, 1 the engine asked for one, 2 running, 9 a number nobody described */
static void field(int ok, double v) { if (ok) rec(" %.0f", v); else rec(" x"); }

/* 12-23 (user: live view): the define of F303 is made once when the page opens and kept, then "22 F3 03" is read about
 * once a second (DPF_POLL) while the page stays open; F303 is cleared when the page closes. Interrupted count (44C0) and
 * history (44D1-44D5) are not shown.
 * Numbers and scales: FreZZZeR/nbtevo-diag signals.py and sas46/idrive7_dpf_app app.json (DDE 7.x/8.3). Tiers, most
 * first (a define with one number the engine does not know is refused whole):
 *   tier 5: + 467E operating mode (bit 1: regeneration running)
 *   tier 4: + 44C2 regeneration lock
 *   tier 3: + 44BB regeneration state
 *   tier 2: + 44B7 engine time since regen
 *   tier 1: + 44BC fuel since regen, 44C1 calculated soot
 *   tier 0: 461B coolant, 44BE soot, 44BD ash, 44BF km, 44C7 average interval, 44EF exhaust, 44F8 pressure difference */
#define DPF_RETRY 10000
#define DPF_POLL 1000
enum { V_COOL, V_SOOT, V_ASH, V_KM, V_EVERY, V_HOT, V_DIFF,   /* tier 0 */
       V_FUEL, V_CALC,                                         /* tier 1 */
       V_TIME,                                                 /* tier 2 */
       V_REGEN,   /* tier 3: 44BB regeneration state */
       V_LOCK,    /* tier 4: 44C2, 0 = not locked */
       V_MODE,    /* tier 5: 467E CoEOM_stOpModeAct */
       V_COUNT };
static const struct { unsigned num; int len; double mul, add; } kDpf[V_COUNT] = {
    {0x461B, 2, 0.01, -100}, {0x44BE, 2, 0.15259, 0}, {0x44BD, 2, 0.15259, 0}, {0x44BF, 4, 0.001, 0},
    {0x44C7, 2, 1, 0}, {0x44EF, 2, 0.031281, -50}, {0x44F8, 2, 0.45777, -10000},
    {0x44BC, 2, 0.1, 0}, {0x44C1, 2, 0.1, 0},
    {0x44B7, 4, 1.0 / 60, 0},
    {0x44BB, 1, 1, 0}, {0x44C2, 1, 1, 0}, {0x467E, 4, 1, 0}};
static const int kTier[6] = {V_FUEL, V_TIME, V_REGEN, V_LOCK, V_MODE, V_COUNT};   /* how many of kDpf each tier defines */
#define HISTORY 5           /* the record keeps its history line, always "x" now */
static int g_ours;          /* F303 holds our define */
static int g_tier = 5;      /* the most this engine took; goes down when a define is refused */
static int g_defined;       /* how many of kDpf the current define holds */
static unsigned g_asked;    /* requests sent by the DPF reader, for the log */
static void dpf_drop(void)
{
    static const u8 drop[4] = {0x2C, 0x03, 0xF3, 0x03};
    u8 a[16];
    ++g_asked;
    ask(ECU_ENGINE, drop, 4, a, sizeof(a), 1000);   /* a refusal only means that nothing was there */
    g_ours = 0;
}
/* define F303 as these numbers: 1 accepted, 0 refused or no answer, E_CLOSED */
static int define_list(const unsigned* num, const int* len, int count)
{
    u8 q[4 + 4 * 16], a[16];
    int i, r;
    q[0] = 0x2C; q[1] = 0x01; q[2] = 0xF3; q[3] = 0x03;
    for (i = 0; i < count; ++i) {
        q[4 + 4 * i] = (u8)(num[i] >> 8); q[5 + 4 * i] = (u8)num[i]; q[6 + 4 * i] = 1; q[7 + 4 * i] = (u8)len[i];
    }
    dpf_drop();
    ++g_asked;
    r = ask(ECU_ENGINE, q, (unsigned)(4 + 4 * count), a, sizeof(a), 1500);
    if (r < 0) return r;   /* E_CLOSED, or no answer (E_TIMEOUT / E_NOWAY) */
    if (r >= 2 && a[0] == 0x6C) return 1;
    if (r > 0) say("engine refused a define of %d numbers (%02X %02X %02X)", count, a[0], r > 1 ? a[1] : 0, r > 2 ? a[2] : 0);
    return 0;
}
static int dpf_define(void)   /* 1 ours now, 0 refused or no answer, E_CLOSED */
{
    unsigned num[V_COUNT];
    int len[V_COUNT], i, r = 0;
    for (i = 0; i < V_COUNT; ++i) { num[i] = kDpf[i].num; len[i] = kDpf[i].len; }
    for (;;) {
        r = define_list(num, len, kTier[g_tier]);
        if (r == E_CLOSED) return r;
        if (r == 1) { g_ours = 1; g_defined = kTier[g_tier]; say("F303 defined: tier %d, %d numbers", g_tier, g_defined); return 1; }
        if (r < 0 || g_tier == 0) return 0;   /* no answer is not a refusal: same tier next time */
        --g_tier;                               /* refused: one of the extra numbers is not this engine's */
    }
}
/* read F303 as defined by define_list(count numbers with these lengths) into raw[]: 1, 0 not ours, E_CLOSED / E_TIMEOUT */
static int read_f303(const int* len, int count, unsigned* raw)
{
    static const u8 get[3] = {0x22, 0xF3, 0x03};
    u8 a[96];
    int i, j, p = 3, bytes = 0, r;
    for (i = 0; i < count; ++i) bytes += len[i];
    ++g_asked;
    r = ask(ECU_ENGINE, get, 3, a, sizeof(a), 1500);
    if (r == E_CLOSED || r == E_TIMEOUT || r == E_NOWAY) return r;
    if (r != 3 + bytes || a[0] != 0x62 || a[1] != 0xF3 || a[2] != 0x03) return 0;
    for (i = 0; i < count; ++i) {
        unsigned x = 0;
        for (j = 0; j < len[i]; ++j) x = x << 8 | a[p++];
        raw[i] = x;
    }
    return 1;
}
static int dpf_read(double* v)
{
    unsigned raw[V_COUNT];
    int len[V_COUNT], i, r;
    for (i = 0; i < V_COUNT; ++i) len[i] = kDpf[i].len;
    if ((r = read_f303(len, g_defined, raw)) != 1) return r;
    for (i = 0; i < g_defined; ++i) v[i] = raw[i] * kDpf[i].mul + kDpf[i].add;
    return 1;
}
/* the record from one reading (got = how many of kDpf are known). The page's record format is kept:
 * rpm, interrupted and the history are always "x" (not asked); the regeneration state (44BB) is field 7. */
/* ---- the regeneration request ----------------------------------------------------------------------------------------- */
enum { RQ_NONE, RQ_CHECKING, RQ_SENDING, RQ_ACCEPTED, RQ_REFUSED, RQ_SILENT, RQ_NOT_SENT, RQ_ACTIVE, RQ_REQUESTED, RQ_DONE };
enum { NO_REQUESTED = 1, NO_ACTIVE, NO_LOCKED, NO_COLD, NO_ENGINE, NO_MOVING, NO_FAULT, NO_WAIT, NO_UNKNOWN };
#define REGEN_PAUSE 600000   /* one request, then none for 10 minutes, whatever the answer was: never sent twice by itself */
static struct { unsigned number; int phase, reason, sent; long long at; double km; } g_rq;
/* a press that was not sent, shown for 12 s; what became of the request before it goes on in g_rq */
static struct { unsigned number; int phase, reason; long long at; } g_no;
static void regen_save(void)
{
    char b[96];
    const int fd = open(RAM_REGEN, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    const int n = snprintf(b, sizeof(b), "%lld %u %d %d %.3f\n", g_rq.at, g_rq.number, g_rq.phase, g_rq.reason, g_rq.km);
    if (fd < 0) return;
    if (write(fd, b, (size_t)n) != n) {}
    close(fd);
}
static void regen_load(void)
{
    char b[96];
    if (read_small(RAM_REGEN, b, sizeof(b)) <= 0 ||
        sscanf(b, "%lld %u %d %d %lf", &g_rq.at, &g_rq.number, &g_rq.phase, &g_rq.reason, &g_rq.km) != 5 || g_rq.at > ms()) {
        memset(&g_rq, 0, sizeof(g_rq));
        return;
    }
    g_rq.sent = 1;
    if (g_rq.phase == RQ_SENDING) g_rq.phase = RQ_SILENT;   /* the program ended while it waited for the answer */
}
static void regen_log(const char* what, const u8* a, int r)
{
    char p[160];
    FILE* f;
    int i;
    say("regeneration: %s", what);
    snprintf(p, sizeof(p), "%s/regen-log.txt", DPF_HOME_DIR);
    if (!(f = fopen(p, "a"))) return;
    fprintf(f, "%ld %s", (long)time(0), what);
    for (i = 0; i < r && i < 8; ++i) fprintf(f, " %02X", a[i]);
    fprintf(f, "\n");
    fclose(f);
}
/* running now, by the engine's own word only (user 12-24: no guess from the exhaust's heat): 467E bit 1, once it was seen
 * at 0 since the start (a bit stuck at 1 proves nothing). 1, 0, or -1 not known */
static int regen_active(int got, const double* v)
{
    static int low;
    if (got > V_MODE) {
        const int bit = (int)(((unsigned)v[V_MODE] >> 1) & 1);
        if (!low) low = access(RAM_MODE_LOW, F_OK) == 0;
        if (!bit && !low) { const int fd = open(RAM_MODE_LOW, O_WRONLY | O_CREAT, 0644); low = 1; if (fd >= 0) close(fd); }
        return bit ? low ? 1 : -1 : 0;
    }
    (void)v;
    return -1;
}
static int dpf_record(unsigned seq, int got, const double* v, int answered);
static void regen_phase(unsigned number, int phase, int reason, unsigned* seq, int got, const double* v)
{
    g_no.number = number; g_no.phase = phase; g_no.reason = reason; g_no.at = ms();
    dpf_record(++*seq, got, v, 1);
}
/* the filter block as this engine unit gives it now (22 5FB4), compared with the same facts read the proven way (F303):
 * the odometer at the last successful regeneration, LSUM = 44D1. 1 = this unit's block has the layout the request is
 * made for, 0 not, or it does not give the block, E_CLOSED. Only reads. */
static int regen_block_known(int show)
{
    static const u8 get[3] = {0x22, 0x5F, 0xB4};
    static const unsigned num[2] = {0x44D1, 0x44B8};
    static const int len[2] = {4, 2};
    u8 a[256];
    unsigned raw[2], lsum, count;
    int r, b, ok, i;
    r = ask(ECU_ENGINE, get, 3, a, sizeof(a), 2000);
    if (r == E_CLOSED) return r;
    if (show) { printf("22 5FB4:"); for (i = 0; i < r; ++i) printf(" %02X", a[i]); printf(" (%d)\n", r); }
    if ((r != 99 && r != 100) || a[0] != 0x62 || a[1] != 0x5F || a[2] != 0xB4) {
        say("filter block 5FB4: %s", r > 0 && a[0] == 0x7F ? "refused" : r > 0 ? "another length" : "no answer");
        return 0;
    }
    b = r - 100;   /* positions as in the request; one less when the answer has no 04 */
    lsum = (unsigned)a[12 + b] << 24 | (unsigned)a[13 + b] << 16 | (unsigned)a[14 + b] << 8 | a[15 + b];
    count = (unsigned)a[50 + b] << 8 | a[51 + b];
    g_ours = 0;
    if ((r = define_list(num, len, 2)) != 1 || (r = read_f303(len, 2, raw)) != 1) { dpf_drop(); return r == E_CLOSED ? r : 0; }
    dpf_drop();
    ok = lsum > 0 && lsum + 1000 > raw[0] && raw[0] + 1000 > lsum;
    say("filter block: last regeneration at %u m, F303 says %u m; count %u, F303 says %u; fuel %u x 0.01 l: %s", lsum, raw[0],
        count, raw[1], (unsigned)a[48 + b] << 8 | a[49 + b], ok ? "same layout" : "NOT the same");
    return ok;
}
/* what speaks against a request now: 0 nothing, or NO_*. Reads only; v: values read just before */
static int regen_refused(int got, const double* v, int show)
{
    static const u8 codes[3] = {0x19, 0x02, 0x0C};
    static u8 a[2048];
    double rpm;
    int r, k;
    if (g_rq.sent && ms() - g_rq.at < REGEN_PAUSE) return NO_WAIT;
    if (got <= V_LOCK || g_dde != 1) return NO_UNKNOWN;
    if (v[V_LOCK] != 0) return NO_LOCKED;
    if (regen_active(got, v) == 1) return NO_ACTIVE;
    /* 44BB = PFltRgn_numRgn: 0 none, 1 the filter wants one (this car 12-24, 38.8 g; no demand yet for BimmerLink, which
     * takes 4-6): the request is let through at both, as BMW's own tool does not ask about it */
    if (v[V_REGEN] == 2 || (v[V_REGEN] >= 4 && v[V_REGEN] <= 6)) return NO_REQUESTED;
    if (v[V_REGEN] != 0 && v[V_REGEN] != 1) return NO_UNKNOWN;
    g_pids = -1;
    /* standing or driving, both (user 2026-12-25: other tools send it on the move too, and it burns on the road anyway);
     * NO_MOVING keeps its number for the page's captions */
    if (!val16(0x0C, 0.25, 0, &rpm)) return NO_UNKNOWN;
    if (rpm <= 0) return NO_ENGINE;
    if (v[V_COOL] <= 75) return NO_COLD;
    r = ask(ECU_ENGINE, codes, 3, a, sizeof(a), 3000);
    if (r < 3 || a[0] != 0x59) return NO_UNKNOWN;
    for (k = 3; k + 4 <= r; k += 4)   /* 480A / 481A: filter heavily loaded, BMW's own condition for the request */
        if ((a[k + 3] & 0x0D) && a[k] == 0x24 && (a[k + 1] == 0x57 || a[k + 1] == 0x58)) return NO_FAULT;
    return regen_block_known(show) == 1 ? 0 : NO_UNKNOWN;
}
static void regen_request(unsigned number, unsigned* seq)
{
    u8 q[REGEN_LEN], a[64];
    double v[V_COUNT];
    int r, no, got = 0;
    memset(v, 0, sizeof(v));
    if (g_ours && dpf_read(v) == 1) got = g_defined;
    regen_phase(number, RQ_CHECKING, 0, seq, got, v);
    if ((no = regen_refused(got, v, 0)) != 0) {
        say("regeneration not asked for: reason %d", no);
        regen_phase(number, RQ_NOT_SENT, no, seq, got, v);
        return;
    }
    g_no.phase = 0; g_rq.number = number; g_rq.phase = RQ_SENDING; g_rq.reason = 0; g_rq.sent = 1; g_rq.at = ms(); g_rq.km = v[V_KM];
    regen_save();   /* before it goes out: if anything ends here, it is not sent again */
    dpf_record(++*seq, got, v, 1);
    regen_block(q);
    g_requesting = 1;
    r = ask(ECU_ENGINE, q, REGEN_LEN, a, sizeof(a), 5000);
    g_requesting = 0;
    if (r >= 3 && a[0] == 0x6E && a[1] == 0x5F && a[2] == 0xB4) { g_rq.phase = RQ_ACCEPTED; regen_log("accepted", a, r); }
    else if (r >= 3 && a[0] == 0x7F && a[1] == 0x2E) { g_rq.phase = RQ_REFUSED; g_rq.reason = a[2]; regen_log("refused", a, r); }
    else { g_rq.phase = RQ_SILENT; regen_log("no confirmation", a, r); }
    regen_save();
    dpf_record(++*seq, got, v, 1);
}
/* after a request: what the engine makes of it, from every reading */
static void regen_follow(int got, const double* v)
{
    const int before = g_rq.phase;
    int active;
    if (!g_rq.sent || got <= V_REGEN) return;
    if (before != RQ_ACCEPTED && before != RQ_SILENT && before != RQ_REQUESTED && before != RQ_ACTIVE) return;
    if (before == RQ_ACCEPTED && ms() - g_rq.at < 5000) return;   /* the engine's answer stays readable first */
    active = regen_active(got, v);
    if (v[V_KM] + 0.5 < g_rq.km) g_rq.phase = RQ_DONE;   /* the km since the last successful one start again: BMW's own sign */
    else if (active == 1) g_rq.phase = RQ_ACTIVE;
    else if (v[V_REGEN] != 0) g_rq.phase = RQ_REQUESTED;
    if (v[V_KM] > g_rq.km) g_rq.km = v[V_KM];
    if (g_rq.phase != before) {
        regen_log(g_rq.phase == RQ_DONE ? "done" : g_rq.phase == RQ_ACTIVE ? "active" : "requested by the engine", 0, 0);
        say("44BB %.0f, 467E %08X, exhaust %.0f, soot %.1f g", v[V_REGEN], got > V_MODE ? (unsigned)v[V_MODE] : 0, v[V_HOT], v[V_SOOT] / 10);
        regen_save();
    }
}
static int dpf_record(unsigned seq, int got, const double* v, int answered)
{
    int state = 1, i;
    if (!answered && !got) state = 4;
    else if (g_dde == 0) state = 5;
    rec("P1 %u %d", seq, state);
    field(got > V_SOOT, v[V_SOOT]); field(got > V_ASH, v[V_ASH]); field(got > V_KM, v[V_KM]);
    field(got > V_EVERY && v[V_EVERY] > 0, v[V_EVERY]); field(got > V_HOT, v[V_HOT]); field(got > V_DIFF, v[V_DIFF]);
    field(got > V_REGEN, v[V_REGEN]); field(got > V_COOL, v[V_COOL]); field(0, 0);
    field(got > V_FUEL, v[V_FUEL]); field(got > V_CALC, v[V_CALC]); field(got > V_LOCK, v[V_LOCK]);
    field(0, 0); field(got > V_TIME, v[V_TIME]);
    { const int on = regen_active(got, v); field(on >= 0, on); }
    rec("\nH");
    for (i = 0; i < HISTORY; ++i) field(0, 0);
    {   /* an old refusal or a finished one is not shown for ever */
        const long long age = g_rq.sent ? ms() - g_rq.at : 0;
        const int old = (g_rq.phase == RQ_REFUSED || g_rq.phase == RQ_DONE) && age > 6 * REGEN_PAUSE;
        if (g_no.phase && ms() - g_no.at < 12000) rec("\nR %u %d %d %lld", g_no.number, g_no.phase, g_no.reason, age / 60000);
        else rec("\nR %u %d %d %lld", g_no.number > g_rq.number ? g_no.number : g_rq.number, old ? 0 : g_rq.phase, g_rq.reason, age / 60000);
    }
    rec("\n");
    rec_write(RAM_DPF);
    return state;
}
static int run_dpf(void)
{
    char cmd[16];
    unsigned n, seq = 0, last;
    int r, bad = 0, got = 0;
    double v[V_COUNT];
    memset(v, 0, sizeof(v));
    rec("P1 0 0 x x x x x x x x x x x x x x x\nH x x x x x\n");
    rec_write(RAM_DPF);
    if ((r = connect_car()) != 0) {
        rec("P1 0 %d x x x x x x x x x x x x x x x\nH x x x x x\n", r == T_LINK ? 2 : 3);
        rec_write(RAM_DPF);
        return 1;
    }
    if (!want_soon(RAM_DPF_WANT, cmd, &n)) return 0;
    regen_load();
    last = !strcmp(cmd, "regen") && !(g_rq.sent && g_rq.number == n) ? n - 1 : n;   /* started by the press itself */
    while (want(RAM_DPF_WANT, cmd, &n)) {
        const long long t = ms();
        int answered = 0;
        got = 0;
        if (g_dde != 0) {
            if (!g_ours) { if ((r = dpf_define()) == E_CLOSED) break; }
            if (g_ours) {
                r = dpf_read(v);
                if (r == E_CLOSED) break;
                answered = r >= 0;
                if (r == 1) got = g_defined;
                else if (r == 0) { say("F303 answer was not ours (another tester?): defining again"); dpf_drop(); }
            }
            if (got && g_dde < 0) {   /* is this the diesel these numbers are for? one OBD coolant read */
                double x;
                ++g_asked;
                if (val8(0x05, 1, -40, &x)) {
                    g_dde = v[V_COOL] - x < 4 && x - v[V_COOL] < 4;
                    if (!g_dde) { say("coolant %.0f vs %.0f: not this engine's numbers", v[V_COOL], x); got = 0; }
                }
            }
        }
        if (got && g_dde == 1) regen_follow(got, v);
        if (n != last && got && g_dde == 1) {   /* a confirmed press on the page; one number is one request at most */
            last = n;
            if (!strcmp(cmd, "regen")) { regen_request(n, &seq); continue; }
        }
        if (dpf_record(++seq, got && g_dde != 0 ? got : 0, v, answered) == 4) {   /* nothing answered: ignition off, or the tunnel went */
            g_pids = -1;
            if (++bad >= 10) break;
        } else bad = 0;
        if (g_once) break;
        {   /* wait out the round; one bad read of the want file (the page rewriting it) does not end the wait */
            int miss = 0;
            while (ms() - t < DPF_POLL && miss < 3 && (n == last || !got)) { miss = want(RAM_DPF_WANT, cmd, &n) ? 0 : miss + 1; usleep(200000); }
        }
    }
    if (g_ours) dpf_drop();
    say("DPF reader ends, %u requests to the engine", g_asked);
    return 0;
}
/* nbt_dpf --check, by hand and read only: would a request be sent now, and does this engine's filter block fit it? */
static int check_regen(void)
{
    static const u8 id[3] = {0x22, 0xF1, 0x50};
    double v[V_COUNT], x;
    u8 a[64];
    int r, i, no, got = 0;
    memset(v, 0, sizeof(v));
    if (connect_car() != 0) { printf("no way to the car\n"); return 1; }
    r = ask(ECU_ENGINE, id, 3, a, sizeof(a), 1500);
    printf("22 F150:"); for (i = 0; i < r; ++i) printf(" %02X", a[i]); printf("\n");
    if (dpf_define() == 1 && dpf_read(v) == 1) got = g_defined;
    if (got && val8(0x05, 1, -40, &x)) g_dde = v[V_COOL] - x < 4 && x - v[V_COOL] < 4;
    printf("values %d of %d, engine %s\n", got, V_COUNT, g_dde == 1 ? "as expected" : "not verified");
    for (i = 0; i < got; ++i) printf("  %04X = %.1f\n", kDpf[i].num, v[i]);
    regen_load();
    no = regen_refused(got, v, 1);
    printf("request now: %s (%d)\n", no ? "would NOT be sent" : "would be sent", no);
    if (no && no != NO_UNKNOWN) printf("filter block: %s\n", regen_block_known(1) == 1 ? "fits" : "does NOT fit");
    dpf_drop();
    return 0;
}
/* ---- fault codes ------------------------------------------------------------------------------------------------------- */
/* the units asked, in this order; what answers is what counts. Names for the page: apps/fault-codes/panel/layout.py */
static const u8 kUnits[] = {0x12, 0x18, 0x19, 0x1C, 0x29, 0x2A, 0x30, 0x38, 0x39, 0x01, 0x40, 0x72, 0x78, 0x60, 0x63, 0x10,
                            0x56, 0x5D, 0x67, 0x6B, 0x6D, 0x6E, 0x71, 0x36, 0x37, 0x0D, 0x16, 0x17, 0x20, 0x21, 0x22, 0x2B,
                            0x2C, 0x35, 0x3D, 0x41, 0x44, 0x50, 0x54, 0x57, 0x61, 0x64, 0x68, 0x73};
#define UNITS (sizeof(kUnits) / sizeof(kUnits[0]))
#define DTCS 24
struct unit { u8 a; int answered, count; u8 dtc[DTCS][4]; };
static struct unit g_unit[UNITS];
/* record: "C1 <seq> <phase> <x> <y> <z>", then one line per code "<unit> <code> <status>" (hex)
 * phase: 0 connecting, 1 reading (x of y units), 2 read (x units answered, y codes), 3 no MOST link, 4 no tunnel,
 *        5 nothing answered, 6 clearing refused (x: 1 engine state unknown, 2 moving, 3 engine running, 4 not in P,
 *        5 codes not saved), 7 clearing (x of y units), 8 cleared (x units cleared, y failed, z codes left) */
static unsigned g_seq;
static void codes_record(int phase, int x, int y, int z)
{
    unsigned i;
    int k;
    rec("C1 %u %d %d %d %d\n", ++g_seq, phase, x, y, z);
    if (phase == 2 || phase == 6 || phase == 8)
        for (i = 0; i < UNITS; ++i)
            for (k = 0; k < g_unit[i].count && k < DTCS; ++k)
                rec("%02X %02X%02X%02X %02X\n", g_unit[i].a, g_unit[i].dtc[k][0], g_unit[i].dtc[k][1], g_unit[i].dtc[k][2],
                    g_unit[i].dtc[k][3]);
    rec_write(RAM_CODES);
}
/* the codes page was closed (12-24): its want file is gone or old, seen twice */
static int page_gone(void)
{
    char cmd[16];
    unsigned n;
    if (want(RAM_CODES_WANT, cmd, &n)) return 0;
    usleep(300000);
    return !want(RAM_CODES_WANT, cmd, &n);
}
/* known: only the units that answered the last time. page: stop (-2) when the page is closed, so that the next page gets
 * the tunnel within seconds (12-24 on the car: a closed page's scan held it for 53 s and the DPF page got no data); never
 * for a clear, which goes on without its page. Units that answered, -1 = no link */
static int scan_all(int known, int show, int page)
{
    static const u8 q[3] = {0x19, 0x02, 0x0C};   /* pending and confirmed ones (status 50 / 40 = not tested: no fault) */
    unsigned i, found = 0;
    for (i = 0; i < UNITS; ++i) {
        static u8 a[4096];
        struct unit* u = &g_unit[i];
        int r, k;
        if (known && !u->answered) continue;
        if (page && page_gone()) return -2;
        if (show && i % 2 == 0) codes_record(1, (int)i, (int)UNITS, 0);
        memset(u, 0, sizeof(*u));
        u->a = kUnits[i];
        r = ask(u->a, kPresent, 2, a, sizeof(a), i < 16 ? 1200 : 600);
        if (r == E_CLOSED) return -1;
        if (r > 0) {
            u->answered = 1;
            ++found;
            r = ask(u->a, q, 3, a, sizeof(a), 3000);
            if (r == E_CLOSED) return -1;
            if (r >= 3 && a[0] == 0x59)
                for (k = 3; k + 4 <= r; k += 4) {
                    if (!(a[k + 3] & 0x0D)) continue;   /* not failed, pending or confirmed: no fault */
                    if (u->count < DTCS) memcpy(u->dtc[u->count], a + k, 4);
                    ++u->count;
                }
        }
    }
    return (int)found;
}
static int code_count(void)
{
    unsigned i;
    int n = 0;
    for (i = 0; i < UNITS; ++i) n += g_unit[i].count > 0 ? g_unit[i].count : 0;
    return n;
}
static int read_codes(void)
{
    const int r = scan_all(0, 1, 1);
    if (r == -2) { say("page closed: the scan stops"); return -1; }
    if (r < 0) { codes_record(3, 0, 0, 0); return -1; }
    if (!r) { codes_record(5, 0, 0, 0); return 0; }
    codes_record(2, r, code_count(), 0);
    say("%d units answered, %d codes", r, code_count());
    return r;
}
/* the engine off and the car standing, shown by the engine itself; P when the gear is known */
static int clear_refused(void)
{
    char g[64];
    double rpm, v;
    g_pids = -1;
    if (!val16(0x0C, 0.25, 0, &rpm) || !val8(0x0D, 1, 0, &v)) return 1;
    if (v > 0) return 2;
    if (rpm > 0) return 3;
    if (read_small(GEAR, g, sizeof(g)) > 0 && atoi(g + strcspn(g, "0123456789")) != 3) return 4;
    return 0;
}
static int history_save(void)
{
    char p[240];
    unsigned i;
    int k, fd, ok;
    FILE* f;
    snprintf(p, sizeof(p), "%s/history", HOME);
    mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/history/codes-%ld.txt", HOME, (long)time(0));
    if (!(f = fopen(p, "w"))) return -1;
    for (i = 0; i < UNITS; ++i)
        for (k = 0; k < g_unit[i].count && k < DTCS; ++k)
            fprintf(f, "%02X %02X%02X%02X %02X\n", g_unit[i].a, g_unit[i].dtc[k][0], g_unit[i].dtc[k][1], g_unit[i].dtc[k][2],
                    g_unit[i].dtc[k][3]);
    ok = fclose(f) == 0;
    fd = open(p, O_RDONLY);
    if (fd >= 0) { fsync(fd); close(fd); }
    return ok ? 0 : -1;
}
static int clear_all(void)
{
    static const u8 q[4] = {0x14, 0xFF, 0xFF, 0xFF};
    unsigned i, n = 0, done = 0, failed = 0;
    int no;
    if ((no = clear_refused()) != 0) { codes_record(6, no, 0, 0); return 2; }
    if (scan_all(0, 1, 0) < 0) { codes_record(3, 0, 0, 0); return 1; }
    for (i = 0; i < UNITS; ++i) n += g_unit[i].count > 0;
    if (!n) { codes_record(8, 0, 0, 0); return 0; }
    if (history_save() < 0) { codes_record(6, 5, 0, 0); return 1; }
    for (i = 0; i < UNITS; ++i) {
        u8 a[64];
        int r;
        if (g_unit[i].count <= 0) continue;
        if ((no = clear_refused()) != 0) { codes_record(6, no, 0, 0); return 2; }
        codes_record(7, (int)(done + failed + 1), (int)n, 0);
        g_clearing = 1;
        r = ask(g_unit[i].a, q, 4, a, sizeof(a), 5000);
        g_clearing = 0;
        if (r > 0 && a[0] == 0x54) ++done; else ++failed;
        say("clear unit %02X: %s", g_unit[i].a, r > 0 && a[0] == 0x54 ? "done" : "failed");
        if (r == E_CLOSED) break;
    }
    sleep(1);
    if (scan_all(0, 0, 0) < 0) { codes_record(3, 0, 0, 0); return 1; }
    codes_record(8, (int)done, (int)failed, code_count());
    return failed ? 1 : 0;
}
static int run_codes(void)
{
    char cmd[16];
    unsigned n, last = 0;
    int r;
    codes_record(0, 0, 0, 0);
    if ((r = connect_car()) != 0) { codes_record(r == T_LINK ? 3 : 4, 0, 0, 0); return 1; }
    if (!want_soon(RAM_CODES_WANT, cmd, &last)) return 0;
    /* the clear page's "Clear codes now" starts this program with "clear" (clear_all reads every unit itself) */
    if (!strcmp(cmd, "clear")) { say("clearing asked"); clear_all(); } else read_codes();
    if (g_once) return 0;
    while (want(RAM_CODES_WANT, cmd, &n)) {
        if (n != last) {
            last = n;
            if (!strcmp(cmd, "clear")) { say("clearing asked"); clear_all(); }
            else read_codes();
        }
        usleep(300000);
    }
    say("codes reader ends");
    return 0;
}

/* ---- the nf-gauges test page (user 2026-12-22: "put nf-gauges' items in and see which come out") --------------------
 * The items of NBTFoundry nf-gauges' (MPL-2.0) pages TEMPERATURES, DPF, TRANSMISSION and MORE that it reads from the
 * engine (OBD service 01 PIDs; nf asks 22 F4<PID> first, which this DDE7 refuses: 22 F400 = 7F 22 31, 12-22), the DSC
 * (29: 22 DBE4 wheel speeds, as an F36 gives them) and the gearbox (18: 22 DA27 selector, 22 4423 shift program), with
 * nf's formulas (src/obd.cpp, src/defs.cpp). Read ONCE when the page opens, again only on the page's first button.
 * A PID that is not in the engine's own list is not sent (nf does the same). 8B is never sent: it holds the
 * regeneration flag (user 12-22: do not ask about regeneration). Soot in grams and km since the last regeneration (nf:
 * definition-file items) come from the DPF page's record: no request.
 * Record: "G1 <seq> <state>" (0 reading, 1 read, 2 no MOST link, 3 no tunnel, 4 engine silent), then one line per
 * item, "<T|D|G|M><order 1..12> <text>"; the page adds iDrive's car data to the same lines. */
#define RAM_GAUGES "/fs/ram3/cardiag-gauges"
#define RAM_GAUGES_WANT "/fs/ram3/cardiag-gauges-want"
static unsigned g_gsent, g_ganswered;
static char g_gwhy[48];
static int gpid(unsigned p, u8* d, unsigned cap)   /* data bytes; -2 not in the engine's list; < 0 no answer */
{
    int r;
    if (!have(p)) return -2;
    ++g_gsent;
    r = pid(p, d, cap);
    if (r > 0) ++g_ganswered;
    return r;
}
static const char* gwhy(int r, unsigned p)
{
    snprintf(g_gwhy, sizeof(g_gwhy), r == -2 ? "not in the engine's list (PID %02X)" : "no answer (PID %02X)", p);
    return g_gwhy;
}
static void gline(char page, int order, const char* label, const char* f, ...)
{
    va_list a;
    char b[96];
    va_start(a, f);
    vsnprintf(b, sizeof(b), f, a);
    va_end(a);
    rec("%c%d %s: %s\n", page, order, label, b);
}
static void gbyte(char page, int order, const char* label, unsigned p, double mul, double add, const char* unit, int dec)
{
    u8 d[8];
    const int r = gpid(p, d, 8);
    if (r >= 1) gline(page, order, label, "engine %.*f %s  [PID %02X]", dec, d[0] * mul + add, unit, p);
    else gline(page, order, label, "%s", gwhy(r, p));
}
static void gword(char page, int order, const char* label, unsigned p, double mul, double add, const char* unit, int dec)
{
    u8 d[8];
    const int r = gpid(p, d, 8);
    if (r >= 2) gline(page, order, label, "engine %.*f %s  [PID %02X]", dec, (d[0] * 256 + d[1]) * mul + add, unit, p);
    else gline(page, order, label, "%s", gwhy(r < 0 ? r : -1, p));
}
/* PIDs 77 (charge air), 78/79 (exhaust), 6B (EGR temperature): A says which sensors are there; the first one */
static void gsensors(char page, int order, const char* label, unsigned p1, unsigned p2, int wide)
{
    u8 d[16];
    unsigned p = have(p1) ? p1 : have(p2) ? p2 : 0, k;
    int r;
    if (!p) {
        if (p2) gline(page, order, label, "not in the engine's list (PID %02X/%02X)", p1, p2);
        else gline(page, order, label, "not in the engine's list (PID %02X)", p1);
        return;
    }
    r = gpid(p, d, sizeof(d));
    if (r < 2) { gline(page, order, label, "%s", gwhy(-1, p)); return; }
    for (k = 0; k < 4; ++k) {
        if (!(d[0] >> k & 1)) continue;
        if (!wide && r > (int)(1 + k)) { gline(page, order, label, "engine %d C  [PID %02X sensor %u]", d[1 + k] - 40, p, k + 1); return; }
        if (wide && r > (int)(2 + 2 * k)) {
            gline(page, order, label, "engine %.0f C  [PID %02X sensor %u]", (d[1 + 2 * k] * 256 + d[2 + 2 * k]) / 10.0 - 40, p, k + 1);
            return;
        }
    }
    gline(page, order, label, "answered, no sensor (A=%02X)  [PID %02X]", d[0], p);
}
static int g_wheels;            /* wheel speeds known */
static double g_wheel[4];
static int read_gauges(unsigned seq)
{
    u8 d[32], a[64];
    unsigned p;
    int r, state = 1;
    double soot = -1, km = -1;
    char b[256];
    g_gsent = g_ganswered = 0;
    rec("G1 %u 0\n", seq);
    rec_write(RAM_GAUGES);
    find_pids();
    g_gsent += 3;
    if (!g_pids) {   /* the engine gave no list of its values: ignition off, or no answer */
        rec("G1 %u 4\n", seq);
        rec_write(RAM_GAUGES);
        say("gauges: the engine gave no PID list");
        return 4;
    }
    {   /* nf-gauges reads every value as 22 F4<PID> first */
        static const u8 q[3] = {0x22, 0xF4, 0x00};
        ++g_gsent;
        r = ask(ECU_ENGINE, q, 3, a, sizeof(a), 1000);
        say("22 F400 (nf-gauges' first way): %s", r >= 1 && a[0] == 0x62 ? "answered" : r >= 3 ? "refused" : "no answer");
    }
    rec("G1 %u %d\n", seq, state);
    /* TEMPERATURES */
    gbyte('T', 1, "COOLANT", 0x05, 1, -40, "C", 0);
    gbyte('T', 2, "OIL", 0x5C, 1, -40, "C", 0);
    gbyte('T', 3, "INTAKE AIR", 0x0F, 1, -40, "C", 0);
    gsensors('T', 4, "CHARGE AIR", 0x77, 0, 0);
    gbyte('T', 5, "AMBIENT", 0x46, 1, -40, "C", 0);
    for (p = 0x3C; p <= 0x3F && !have(p); ++p) {}
    if (p <= 0x3F) gword('T', 6, "CATALYST", p, 0.1, -40, "C", 0);
    else gline('T', 6, "CATALYST", "not in the engine's list (PID 3C-3F)");
    gsensors('T', 7, "EXHAUST", 0x78, 0x79, 1);
    /* DPF */
    {
        const char* no8b = have(0x8B) ? "in the engine's list, not asked (holds the regeneration flag)" : "not in the engine's list (PID 8B)";
        gline('D', 1, "SOOT LOAD %", "%s", no8b);
        gline('D', 2, "REGENERATION", "%s", no8b);
        gline('D', 6, "REGEN EVERY (km)", "%s", no8b);
        gline('D', 7, "REGEN EVERY (min)", "%s", no8b);
    }
    p = have(0x7A) ? 0x7A : have(0x7B) ? 0x7B : 0;
    if (!p) gline('D', 3, "PRESSURE DROP", "not in the engine's list (PID 7A/7B)");
    else if ((r = gpid(p, d, 8)) >= 3 && (d[0] & 1))
        gline('D', 3, "PRESSURE DROP", "engine %.0f mbar  [PID %02X]", (double)(short)(d[1] << 8 | d[2]) / 100.0 * 10, p);
    else gline('D', 3, "PRESSURE DROP", "%s", gwhy(-1, p));
    if (!have(0x7C)) {
        gline('D', 4, "FILTER INLET", "not in the engine's list (PID 7C)");
        gline('D', 5, "FILTER OUTLET", "not in the engine's list (PID 7C)");
    } else if ((r = gpid(0x7C, d, 16)) >= 5) {
        const int in = d[0] & 1 ? 1 : d[0] & 4 ? 5 : 0, out = d[0] & 2 ? 3 : d[0] & 8 ? 7 : 0;
        if (in && r > in + 1) gline('D', 4, "FILTER INLET", "engine %.0f C  [PID 7C]", (d[in] * 256 + d[in + 1]) / 10.0 - 40);
        else gline('D', 4, "FILTER INLET", "answered, no inlet sensor  [PID 7C]");
        if (out && r > out + 1) gline('D', 5, "FILTER OUTLET", "engine %.0f C  [PID 7C]", (d[out] * 256 + d[out + 1]) / 10.0 - 40);
        else gline('D', 5, "FILTER OUTLET", "answered, no outlet sensor  [PID 7C]");
    } else {
        gline('D', 4, "FILTER INLET", "%s", gwhy(-1, 0x7C));
        gline('D', 5, "FILTER OUTLET", "%s", gwhy(-1, 0x7C));
    }
    if (read_small(RAM_DPF, b, sizeof(b)) > 0) {   /* "P1 <seq> <state> <soot 0.1 g> <ash> <km> ..." */
        char s1[16], s2[16], s3[16];
        int st;
        if (sscanf(b, "P1 %*u %d %15s %15s %15s", &st, s1, s2, s3) == 4 && st == 1) {
            if (s1[0] != 'x') soot = atof(s1) / 10;
            if (s3[0] != 'x') km = atof(s3);
        }
    }
    if (soot >= 0) gline('D', 8, "SOOT MASS", "%.1f g  [our F303 read, from the DPF page]", soot);
    else gline('D', 8, "SOOT MASS", "open the DPF page once (nf: definition-file item)");
    if (km >= 0) gline('D', 9, "SINCE REGEN", "%.0f km  [our F303 read, from the DPF page]", km);
    else gline('D', 9, "SINCE REGEN", "open the DPF page once (nf: definition-file item)");
    /* TRANSMISSION */
    {
        static const u8 q[3] = {0x22, 0xDB, 0xE4};
        ++g_gsent;
        r = ask(0x29, q, 3, a, sizeof(a), 1500);
        g_wheels = r >= 11 && a[0] == 0x62 && a[1] == 0xDB && a[2] == 0xE4;
        if (g_wheels) {
            int i;
            ++g_ganswered;
            for (i = 0; i < 4; ++i) g_wheel[i] = (short)(a[3 + 2 * i] << 8 | a[4 + 2 * i]) / 100.0;
            gline('G', 1, "WHEELS", "DSC FL %.0f  FR %.0f  RL %.0f  RR %.0f km/h  [29: 22 DBE4]", g_wheel[0], g_wheel[1], g_wheel[2], g_wheel[3]);
        } else gline('G', 1, "WHEELS", "DSC %s  [29: 22 DBE4]", r >= 3 ? "refused" : "no answer");
        if (!g_wheels) gline('G', 2, "SLIP", "no wheel speeds");
        else {
            double s[4];
            int i, low = 0;
            for (i = 0; i < 4; ++i) {   /* nf slip_of: against the slower wheel of the same side */
                const double ref = g_wheel[i] < g_wheel[i ^ 2] ? g_wheel[i] : g_wheel[i ^ 2];
                if (ref < 5) low = 1;
                s[i] = ref >= 5 ? (g_wheel[i] - ref) / ref * 100 : 0;
            }
            if (low) gline('G', 2, "SLIP", "needs 5+ km/h on every wheel");
            else gline('G', 2, "SLIP", "FL %+.1f%%  FR %+.1f%%  RL %+.1f%%  RR %+.1f%%", s[0], s[1], s[2], s[3]);
        }
    }
    gbyte('G', 3, "SPEED", 0x0D, 1, 0, "km/h", 0);
    {   /* selector lever: pos 3, 2 bytes */
        static const u8 q[3] = {0x22, 0xDA, 0x27};
        ++g_gsent;
        r = ask(0x18, q, 3, a, sizeof(a), 1500);
        if (r >= 7 && a[0] == 0x62) {
            const unsigned c = a[5] << 8 | a[6];
            ++g_ganswered;
            gline('G', 8, "SELECTOR", "gearbox code %u (nf: %s), raw %02X %02X %02X %02X  [18: 22 DA27]", c,
                  c == 0 || c == 3 ? "D" : c >= 4 && c <= 6 ? "S or M" : c == 7 ? "M" : c == 1 ? "R" : c == 2 ? "N" :
                  c >= 0x0A && c <= 0x0E ? "pushed" : "?", a[3], a[4], a[5], a[6]);
        } else gline('G', 8, "SELECTOR", "gearbox %s  [18: 22 DA27]", r >= 3 ? "refused" : "no answer");
    }
    {   /* shift program: pos 1, 2 bytes */
        static const u8 q[3] = {0x22, 0x44, 0x23};
        ++g_gsent;
        r = ask(0x18, q, 3, a, sizeof(a), 1500);
        if (r >= 5 && a[0] == 0x62) {
            const unsigned c = a[3] << 8 | a[4];
            ++g_ganswered;
            gline('G', 9, "SHIFT PROGRAM", "gearbox code %u (nf: %s)  [18: 22 4423]", c,
                  c == 0 ? "XE, manual" : c == 8 ? "STEPTR, manual" : c == 2 ? "S, sport" : c == 3 ? "XS, sport" : "?");
        } else gline('G', 9, "SHIFT PROGRAM", "gearbox %s  [18: 22 4423]", r >= 3 ? "refused" : "no answer");
    }
    if (have(0x62) && have(0x63)) {
        u8 e[8];
        if (gpid(0x62, d, 8) >= 1 && gpid(0x63, e, 8) >= 2)
            gline('G', 10, "TORQUE", "engine %.0f Nm  [PID 62 x 63]", (d[0] - 125) * (e[0] * 256 + e[1]) / 100.0);
        else gline('G', 10, "TORQUE", "no answer (PID 62/63)");
    } else gline('G', 10, "TORQUE", "not in the engine's list (PID %s)", have(0x62) ? "63" : have(0x63) ? "62" : "62/63");
    gword('G', 11, "RPM", 0x0C, 0.25, 0, "rpm", 0);
    gline('G', 12, "TYRES, XDRIVE, GEARBOX OIL", "nf-gauges has no built-in source");
    /* MORE */
    gword('M', 1, "BATTERY", 0x42, 0.001, 0, "V", 2);
    gbyte('M', 4, "FUEL SUPPLY", 0x0A, 3, 0, "kPa", 0);
    if (have(0x69)) {
        const int n = gpid(0x69, d, 8);
        if (n >= 3) gline('M', 5, "EGR", "engine commanded %.0f %%, actual %.0f %%  [PID 69]", d[1] * 100 / 255.0, d[2] * 100 / 255.0);
        else gline('M', 5, "EGR", "%s", gwhy(-1, 0x69));
    } else gbyte('M', 5, "EGR", 0x2C, 100 / 255.0, 0, "% commanded", 0);
    gsensors('M', 6, "EGR TEMP", 0x6B, 0, 0);
    gword('M', 7, "NOX", 0x83, 1, 0, "ppm", 0);
    gword('M', 8, "LAMBDA TARGET", 0x44, 2 / 65536.0, 0, "", 2);
    p = have(0x0B) ? 0x0B : have(0x87) ? 0x87 : 0x70;
    if (p == 0x87) gword('M', 9, "MANIFOLD", 0x87, 1 / 32.0, 0, "kPa", 0);
    else gbyte('M', 9, "MANIFOLD", p, 1, 0, "kPa", 0);
    gbyte('M', 10, "BAROMETRIC", 0x33, 1, 0, "kPa", 0);
    if (have(0x06) || have(0x07)) {
        u8 e[8];
        const int s = gpid(0x06, d, 8), l = gpid(0x07, e, 8);
        if (s < 1 || l < 1) gline('M', 11, "FUEL TRIM", "short %s, long %s  [PID 06/07]", s >= 1 ? "answered" : "--", l >= 1 ? "answered" : "--");
        else gline('M', 11, "FUEL TRIM", "engine short %+.1f %%, long %+.1f %%  [PID 06/07]", (d[0] - 128) * 100 / 128.0, (e[0] - 128) * 100 / 128.0);
    } else gline('M', 11, "FUEL TRIM", "not in the engine's list (PID 06/07)");
    gbyte('M', 12, "PEDAL", 0x49, 100 / 255.0, 0, "%", 0);
    rec_write(RAM_GAUGES);
    say("gauges read once: %u requests, %u answered; nothing more is sent until the page's read-again button", g_gsent, g_ganswered);
    return state;
}
static int run_gauges(void)
{
    char cmd[16];
    unsigned n, last = 0, seq = 0;
    int r;
    rec("G1 0 0\n");
    rec_write(RAM_GAUGES);
    if ((r = connect_car()) != 0) {
        rec("G1 0 %d\n", r == T_LINK ? 2 : 3);
        rec_write(RAM_GAUGES);
        return 1;
    }
    if (!want_soon(RAM_GAUGES_WANT, cmd, &last)) return 0;
    read_gauges(++seq);
    if (g_once) return 0;
    while (want(RAM_GAUGES_WANT, cmd, &n)) {
        if (n != last) { last = n; read_gauges(++seq); }
        usleep(300000);
    }
    say("gauges reader ends, %u readings", seq);
    return 0;
}

/* one request by hand, if allowed() lets it through: cardiag raw 12 22F303 */
static int raw(const char* ecu, const char* hex)
{
    u8 q[8], a[600];
    unsigned n = 0, v;
    int r, i;
    while (n < 8 && sscanf(hex + 2 * n, "%2x", &v) == 1) { q[n++] = (u8)v; if (strlen(hex) <= 2 * n) break; }
    r = ask((unsigned)strtoul(ecu, 0, 16), q, n, a, sizeof(a), 2000);
    printf("%s %s:", ecu, hex);
    if (r < 0) printf(" %s", r == E_FORBIDDEN ? "not a reading request" : r == E_TIMEOUT ? "no answer" : "no way (tunnel)");
    for (i = 0; i < r; ++i) printf(" %02X", a[i]);
    printf("\n");
    return r < 0;
}

/* the lock every myNBT reader takes, so two programs never use the tunnel at once. A page that just closed may hold it a
 * little longer: tried for 20 s, or for a page (its want file) as long as that page is open (12-24), with the sign of
 * life going, so that the page starts no second program */
static int take_lock(const char* page)
{
    struct flock l;
    char cmd[16];
    unsigned n;
    int fd, i, miss = 0;
    if ((fd = open(LOCK, O_WRONLY | O_CREAT, 0644)) < 0) return -1;
    memset(&l, 0, sizeof(l));
    l.l_type = F_WRLCK;
    for (i = 0; page || i < 40; ++i) {
        if (fcntl(fd, F_SETLK, &l) != -1) return 0;
        if (page) {
            miss = want(page, cmd, &n) ? 0 : miss + 1;
            if (miss > (i < 20 ? 20 : 3)) break;   /* the page writes its first want file a moment after it starts us */
        }
        usleep(500000);
    }
    close(fd);
    return -1;
}

int main(int argc, char** argv)
{
    const char* name = strrchr(argv[0], '/') ? strrchr(argv[0], '/') + 1 : argv[0];
    const char* e;
    int i;
    if ((e = getenv("CARDIAG_HOME")) != 0) HOME = e;
    if ((e = getenv("CARDIAG_GEAR")) != 0) GEAR = e;
    if ((e = getenv("CARDIAG_DPF_HOME")) != 0) DPF_HOME_DIR = e;
    if ((e = getenv("CARDIAG_LOCK")) != 0) LOCK = e;
    for (i = 1; i < argc; ++i) if (!strcmp(argv[i], "--once")) g_once = 1;
    setvbuf(stdout, 0, _IOLBF, 0);
    {
        const char* page = 0;
        if (!g_once && argc == 1) {
            if (!strcmp(name, "nbt_dpf")) { page = RAM_DPF_WANT; g_alive = RAM_DPF "-alive"; }
            if (!strcmp(name, "nbt_codes")) { page = RAM_CODES_WANT; g_alive = RAM_CODES "-alive"; }
        }
        if (take_lock(page) < 0) { say("%s: another reader holds the tunnel", name); return 7; }
    }
    say("%s starts", name);
    if (!strcmp(name, "nbt_dpf") && argc > 1 && !strcmp(argv[1], "--check")) return check_regen();
    if (!strcmp(name, "nbt_dpf")) { g_alive = RAM_DPF "-alive"; return run_dpf(); }
    if (!strcmp(name, "nbt_codes")) { g_alive = RAM_CODES "-alive"; return run_codes(); }
    if (!strcmp(name, "nbt_gauges")) { g_alive = RAM_GAUGES "-alive"; return run_gauges(); }
    if (argc > 3 && !strcmp(argv[1], "raw")) {
        int r = 0;
        if (connect_car() != 0) return 3;
        for (i = 3; i < argc; ++i) r |= raw(argv[2], argv[i]);
        return r;
    }
    fprintf(stderr, "usage: nbt_dpf [--once] | nbt_codes [--once] | nbt_gauges [--once] | cardiag raw <unit> <hex>...\n");
    return 2;
}
