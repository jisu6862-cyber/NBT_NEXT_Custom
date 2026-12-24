/* most.c - MOST link to the NBT's DSYSMOSTServer through libsys_dsi_colibry (dlopen, no vendor headers).
   C port of the DSI/MOST client logic of nbt-android-auto (ref/dsi_client.cpp, ref/most/client.cpp by nanaisu,
   NBT-AAD, PolyForm Noncommercial 1.0.0), reduced to: register a client, wait for the link, send messages. */
#include "qnx.h"
#include "most.h"

typedef void (*FnConnCtor)(void *);
typedef int  (*FnConnAdd)(void *, void *);
typedef void (*FnConnStart)(void *);
typedef void (*FnCliCtor)(void *, const char *, const char *, int, int);
typedef void (*FnSetNotif)(void *, unsigned);
typedef void (*FnStreamCtorOld)(void *, void *, void *, unsigned, unsigned, unsigned, const void *, const void *, int);
typedef void (*FnStreamWriteInt)(void *, const int *);
typedef int  (*FnStreamSend)(void *, int);
typedef void (*FnStreamDtor)(void *);

static FnConnCtor connCtor; static FnConnAdd connAdd; static FnConnStart connStart; static FnCliCtor cliCtor;
static FnSetNotif setNotif; static FnStreamCtorOld streamCtor; static FnStreamWriteInt streamWriteInt;
static FnStreamSend streamSend; static FnStreamDtor streamDtor; static void *vtable;
static void *g_conn; static char *g_cli;
static volatile int g_attached, g_answered;
static volatile unsigned g_clientId = 0xffffffffu, g_dev, g_comm;
static const char *g_name;
int most_verbose = 1;

#define REQ_REGISTER_CLIENT 0xF
#define REQ_PROCESS_MESSAGE 0x2
#define INFO_CLIENT_RESPONSE 0x80000000u
#define ATTR_COMM_STATE 0xC0000000u
static const unsigned subs[] = { 0xC0000002u, 0xC0000003u, 0xC0000001u, 0x80000001u, 0x80000002u,
                                 0x80000003u, 0x80000004u, 0x80000005u, 0x80000006u, 0x80000007u };

static void *need(void *lib, const char *n)
{
    void *p = dlsym(lib, n);
    if (!p) printf("[most] dlsym %s MISSING\n", n);
    return p;
}

/* one DSI request: stream on the client's channel, payload written word by word (the car's library only exports
   write<int>), sent, destroyed. Same field offsets as the reference client. */
static int dsi_send(unsigned reqId, const unsigned char *p, unsigned n)
{
    unsigned long long storage[(0xBC + 64) / 8 + 1];
    char *st = (char *)storage;
    unsigned i;
    int rc;
    memset(storage, 0, sizeof storage);
    streamCtor(st, g_cli + 0x130, g_cli + 0x138, 0x100u, 7u, reqId, g_cli + 0x110, g_cli + 0x118, 0);
    for (i = 0; i < n; i += 4) {
        int w = 0;
        memcpy(&w, p + i, n - i < 4 ? n - i : 4);
        streamWriteInt(st, &w);
    }
    rc = streamSend(st, -1);
    streamDtor(st);
    return rc;
}

static unsigned rd32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

/* callbacks: called by the library as C++ virtuals, i386 cdecl with `this` first */
static void onAttached(void *self)
{
    unsigned char b[64];
    unsigned n = (unsigned)strlen(g_name) + 1, k;
    (void)self;
    g_attached = 1; g_answered = 0;
    memset(b, 0, sizeof b);
    memcpy(b, &n, 4); memcpy(b + 4, g_name, n);
    k = 4 + ((n + 3) & ~3u);
    if (most_verbose) printf("[most] attached, registering %s\n", g_name);
    dsi_send(REQ_REGISTER_CLIENT, b, k);
    for (k = 0; k < sizeof subs / sizeof subs[0]; ++k) setNotif(g_cli, subs[k]);
}
static void onDetached(void *self) { (void)self; g_attached = 0; g_answered = 0; printf("[most] detached\n"); }
static void onData(void *self, void *is)
{
    const char *s = (const char *)is;
    unsigned id, len;
    const unsigned char *pl;
    (void)self;
    if (!s) return;
    id = *(const unsigned *)(s + 0x48); len = *(const unsigned *)(s + 0x08); pl = *(const unsigned char *const *)(s + 0x10);
    if (id == INFO_CLIENT_RESPONSE && len >= 6) {
        g_clientId = rd32(pl); g_dev = pl[4] | pl[5] << 8; g_answered = 1;
        if (most_verbose) printf("[most] registered: client %u device 0x%04X\n", g_clientId, g_dev);
        setNotif(g_cli, ATTR_COMM_STATE);
    } else if (id == ATTR_COMM_STATE && len >= 4) {
        g_comm = rd32(pl);
        if (most_verbose) printf("[most] comm state %u\n", g_comm);
    }
}
static void *connThread(void *a) { (void)a; connStart(g_conn); printf("[most] connection loop ended\n"); return 0; }

int most_up(void) { return g_attached && g_answered && g_clientId != 0xffffffffu; }
unsigned most_device(void) { return g_dev; }

int most_open(const char *clientName)
{
    void *lib = dlopen("/opt/sys/lib/libsys_dsi_colibry.so.3", RTLD_NOW | RTLD_GLOBAL);
    void **vt;
    pthread_t t;
    g_name = clientName;
    if (!lib) { printf("[most] dlopen failed: %s\n", dlerror()); return 0; }
    connCtor = (FnConnCtor)need(lib, "_ZN14CDSIConnectionC1Ev");
    connAdd = (FnConnAdd)need(lib, "_ZN14CDSIConnection3addER10CDSIClient");
    connStart = (FnConnStart)need(lib, "_ZN14CDSIConnection5startEv");
    cliCtor = (FnCliCtor)need(lib, "_ZN10CDSIClientC1EPKcS1_ii");
    setNotif = (FnSetNotif)need(lib, "_ZN10CDSIClient15setNotificationEj");
    streamCtor = (FnStreamCtorOld)need(lib, "_ZN11CDSIOStreamC1ER11CDSIChannelR13CDSITCPSocketN3DSI11RequestTypeENS4_7CommandEjRK8SPartyIDS9_i");
    streamWriteInt = (FnStreamWriteInt)need(lib, "_ZN11CDSIOStream5writeIiEEvRKT_");
    streamSend = (FnStreamSend)need(lib, "_ZN11CDSIOStream4sendEi");
    streamDtor = (FnStreamDtor)need(lib, "_ZN11CDSIOStreamD1Ev");
    vtable = need(lib, "_ZTV10CDSIClient");
    if (!connCtor || !connAdd || !connStart || !cliCtor || !setNotif || !streamCtor || !streamWriteInt ||
        !streamSend || !streamDtor || !vtable) return 0;
    g_conn = calloc(1, 0x8c + 64);
    g_cli = (char *)calloc(1, 0x14c + 64);
    vt = (void **)calloc(32, sizeof(void *));
    if (!g_conn || !g_cli || !vt) return 0;
    connCtor(g_conn);
    cliCtor(g_cli, "DSYSMOSTServer", "MOSTSubSystemIntel", 4, 4);
    memcpy(vt, (char *)vtable + 8, 32 * sizeof(void *));
    vt[3] = (void *)onAttached; vt[4] = (void *)onDetached; vt[7] = (void *)onData;
    *(void ***)g_cli = vt;
    connAdd(g_conn, g_cli);
    if (pthread_create(&t, 0, connThread, 0) != 0) { printf("[most] thread failed\n"); return 0; }
    pthread_detach(t);
    return 1;
}

/* one MOST message: u32 client, then MessageType (see the reference msg.hpp), payload 4-byte padded */
int most_send(unsigned dst, unsigned fblock, unsigned inst, unsigned fkt, unsigned op, unsigned tx,
              unsigned varTag, unsigned varVal, const unsigned char *data, unsigned n)
{
    unsigned char b[1024];
    unsigned k;
    int rc;
    if (!most_up()) return -100;
    if (n > sizeof b - 40) return -101;
    memset(b, 0, 36 + n + 4);
    memcpy(b, (const void *)&g_clientId, 4);
    memcpy(b + 4, &tx, 4); memcpy(b + 8, &varTag, 4); memcpy(b + 12, &varVal, 4);
    b[16] = dst & 0xff; b[17] = dst >> 8; b[18] = g_dev & 0xff; b[19] = g_dev >> 8;
    b[20] = fblock; b[21] = inst; b[22] = fkt & 0xff; b[23] = fkt >> 8; b[24] = op;
    memcpy(b + 28, (const void *)&g_clientId, 4);
    memcpy(b + 32, &n, 4);
    memcpy(b + 36, data, n);
    k = (36 + n + 3) & ~3u;
    rc = dsi_send(REQ_PROCESS_MESSAGE, b, k);
    if (most_verbose > 1) printf("[most] TX %04X->%04X %02X/%02X fkt=%03X op=%X len=%u rc=%d\n", g_dev, dst, fblock, inst, fkt, op, n, rc);
    return rc;
}