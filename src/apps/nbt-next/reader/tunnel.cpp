// The MOST diagnostic tunnel for cardiag (see tunnel.h). Built on myNBT's MOST client (platform/most-dsi, from NBT-AAD,
// PolyForm Noncommercial: personal use) the same way as its sport reader (platform/sport-reader/transport.cpp):
// one sender thread, because a DSI send can block; the caller waits for the answer with a deadline. 2026-12-18
#include "tunnel.h"
#include "most/client.hpp"
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

namespace {
namespace most = nbt::most;
enum { kBlock = 6, kInst = 0xF0, kFunction = 0x050, kKey = (kBlock << 8) | kInst, kCap = 8192 };

long long nowMs() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
unsigned be16(const uint8_t* p) { return (unsigned)p[0] << 8 | p[1]; }

struct Tunnel {
    most::Client most;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    bool started, up, lost, ambiguous;
    unsigned target, device;
    // the request in flight
    bool waiting, answered, pending, refused, queued, sending, sent_ok;
    unsigned unit, sid, reason;
    uint8_t answer[kCap];
    unsigned length;
    most::Msg out;
};
Tunnel g;

void registry(uint32_t id, const uint8_t* p, uint32_t len, void*) {
    if (id != most::kAttrRegistry || len < 4) return;
    const unsigned count = most::rdLe32(p);
    if (count > (len - 4) / 4) return;
    unsigned address = 0;
    bool two = false;
    for (unsigned i = 0; i < count; ++i) {
        const uint8_t* e = p + 4 + 4 * i;
        if (most::rdLe16(e + 2) != kKey) continue;
        const unsigned c = most::rdLe16(e);
        if (!c || c == 0xFFFF) continue;
        if (address && c != address) two = true;
        address = c;
    }
    pthread_mutex_lock(&g.lock);
    if (two) g.ambiguous = true;
    else if (address) g.target = address;
    pthread_cond_broadcast(&g.wake);
    pthread_mutex_unlock(&g.lock);
}

void link(most::LinkState state, void*) {
    pthread_mutex_lock(&g.lock);
    if (state == most::kUp) { g.up = true; g.device = g.most.deviceId(); }
    else if (g.up || state == most::kRefused) g.lost = true;
    pthread_cond_broadcast(&g.wake);
    pthread_mutex_unlock(&g.lock);
}

void receive(const most::View& m, void*) {
    const uint8_t* p = m.data;
    pthread_mutex_lock(&g.lock);
    if (g.waiting && !g.answered && m.src == g.target && (!m.dst || !g.device || m.dst == g.device) && m.op == 0xC &&
        p && m.len >= 5 && be16(p) == 0xF063) {
        if (p[2] == 0x7F && p[3] == 0x31) {                       // the head unit's own routine refused or busy
            if (p[4] == 0x78) g.pending = true;
            else { g.refused = true; g.reason = p[4]; g.answered = true; }
        } else if (m.len >= 9 && p[2] == 0x71 && p[3] == 1 && be16(p + 4) == 0x0F0B && p[6] == g.unit &&
                   be16(p + 7) == m.len - 9 && m.len > 9) {
            const uint8_t* u = p + 9;
            const unsigned n = (unsigned)m.len - 9;
            if (u[0] == 0x7F && n >= 3 && u[1] == g.sid && u[2] == 0x78) g.pending = true;
            else if (u[0] == g.sid + 0x40 || (u[0] == 0x7F && n >= 2 && u[1] == g.sid)) {
                g.length = n < kCap ? n : kCap;
                memcpy(g.answer, u, g.length);
                g.answered = true;
            }
        }
        pthread_cond_broadcast(&g.wake);
    }
    pthread_mutex_unlock(&g.lock);
}

void* sender(void*) {
    const bool ok = g.most.start("NBTPROJ_DIAG");
    pthread_mutex_lock(&g.lock);
    if (!ok) g.lost = true;
    pthread_cond_broadcast(&g.wake);
    for (;;) {
        while (!g.queued) pthread_cond_wait(&g.wake, &g.lock);
        g.queued = false;
        g.sending = true;
        most::Msg msg = g.out;
        pthread_mutex_unlock(&g.lock);
        const bool sent = g.most.send(msg);
        pthread_mutex_lock(&g.lock);
        g.sending = false;
        g.sent_ok = sent;
        if (!sent) g.answered = true, g.refused = false, g.length = 0;
        pthread_cond_broadcast(&g.wake);
    }
    return 0;
}

// waits on the condition until the deadline; false when it passed
bool waitUntil(long long until) {
    const long long left = until - nowMs();
    if (left <= 0) return false;
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += left / 1000;
    t.tv_nsec += (left % 1000) * 1000000;
    if (t.tv_nsec >= 1000000000) { ++t.tv_sec; t.tv_nsec -= 1000000000; }
    pthread_cond_timedwait(&g.wake, &g.lock, &t);
    return true;
}
}

extern "C" int tunnel_open(int wait_ms) {
    if (!g.started) {
        pthread_mutex_init(&g.lock, 0);
        pthread_cond_init(&g.wake, 0);
        pthread_t t;
        if (!g.most.setInfoTap(&registry, 0) || !g.most.addDevCtrl(kKey) || !g.most.addLinkListener(&link, 0) ||
            !g.most.addRoute(kBlock, kInst, kFunction, most::kAny, &receive, 0) || pthread_create(&t, 0, &sender, 0))
            return T_LINK;
        g.started = true;
    }
    const long long until = nowMs() + wait_ms;
    pthread_mutex_lock(&g.lock);
    while (!g.lost && !(g.up && g.target && g.device) && waitUntil(until)) {}
    const int r = g.lost || !g.up ? T_LINK : g.ambiguous || !g.target || !g.device ? T_REFUSED : 0;
    pthread_mutex_unlock(&g.lock);
    return r;
}

extern "C" int tunnel_ask(unsigned unit, const unsigned char* q, unsigned n, unsigned char* a, unsigned cap, int wait_ms) {
    if (!g.started || !n || n > 128) return T_LINK;   // 100: the regeneration request (12-23)
    pthread_mutex_lock(&g.lock);
    const long long free_by = nowMs() + 3000;   // the last send may return only after its answer
    while ((g.sending || g.queued) && !g.lost && waitUntil(free_by)) {}
    if (g.lost || !g.up || !g.target || g.sending || g.queued) {   // a send that never came back: no way on
        pthread_mutex_unlock(&g.lock);
        return T_LINK;
    }
    most::Msg& m = g.out;
    m.src = 0; m.dst = (uint16_t)g.target; m.fblock = kBlock; m.inst = kInst; m.fkt = kFunction;
    m.opType = 0; m.txType = 0; m.varTag = 1; m.varVal = 0; m.hdrTag = 0xFFFFu;
    const uint8_t head[9] = {0x63, 0xF0, 0x31, 0x01, 0x0F, 0x0B, (uint8_t)unit, (uint8_t)(n >> 8), (uint8_t)n};
    m.data.assign(head, head + 9);
    m.data.insert(m.data.end(), q, q + n);
    g.unit = unit; g.sid = q[0]; g.reason = 0; g.length = 0;
    g.waiting = true; g.answered = g.pending = g.refused = false;
    g.queued = true;
    pthread_cond_broadcast(&g.wake);
    const long long start = nowMs();
    long long until = start + (wait_ms > 0 ? wait_ms : 2000);
    bool extended = false;
    while (!g.answered && !g.lost) {
        if (g.pending && !extended) { extended = true; until = nowMs() + 5000; }
        if (!waitUntil(until)) break;
    }
    int r;
    if (g.answered && g.refused) r = T_REFUSED;
    else if (g.answered && g.length) {
        r = (int)(g.length < cap ? g.length : cap);
        memcpy(a, g.answer, (size_t)r);
    } else r = g.lost || (g.answered && !g.sent_ok) ? T_LINK : T_TIMEOUT;
    g.waiting = false;
    pthread_mutex_unlock(&g.lock);
    usleep(60000);   // a little room between requests, as myNBT's readers keep
    return r;
}

extern "C" unsigned tunnel_reason(void) { return g.reason; }
