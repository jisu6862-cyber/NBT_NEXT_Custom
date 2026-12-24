/* hudsendd: resident HUD sender. Keeps one MOST link open (one registration, one device id) and sends the HUD
   messages written to a FIFO, so hud-text.sh no longer starts an nbt_knob per update.

   FIFO line format (one line = one batch, sent in order, back to back):
       fkt,hex fkt,hex ...                       HUD frame: dst 0101, FBlock 82, inst 00, op 6, tx 0, var 1/0
       dst,fblock,inst,fkt,op,tx,hex             full form (hex numbers, same order as nbt_knob --send minus var/hdr)
   Lines starting with '#' are ignored. "#quit" stops the daemon.

   usage: hudsendd [fifo] [pidfile]      defaults /fs/ram3/hudsend.fifo /fs/ram3/hudsend.pid
   env:   HUDSEND_GAP_US  pause between two messages of a batch (default 0)
          HUDSEND_V       1 = log every batch, 2 = every message */
#include "qnx.h"
#include "most.h"

static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static long now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static unsigned gap_us;
static int verbose;
static unsigned long batches, msgs, fails;

/* one token -> one message; returns the most_send result, or -200 for a token that does not parse */
static int send_token(const char *s, unsigned len)
{
    unsigned v[6], nv = 0, n = 0, i = 0;
    unsigned char d[600];
    const char *h;
    /* the numbers before the last comma, then the hex payload */
    unsigned commas = 0;
    for (i = 0; i < len; ++i) if (s[i] == ',') ++commas;
    if (commas != 1 && commas != 6) return -200;
    i = 0;
    while (nv < commas) {
        unsigned x = 0;
        int k;
        while (i < len && s[i] != ',') { if ((k = hexval(s[i])) < 0) return -200; x = x << 4 | (unsigned)k; ++i; }
        v[nv++] = x; ++i;
    }
    h = s + i; len -= i;
    if (len & 1) return -200;
    for (i = 0; i + 1 < len && n < sizeof d; i += 2) {
        int a = hexval(h[i]), b = hexval(h[i + 1]);
        if (a < 0 || b < 0) return -200;
        d[n++] = (unsigned char)(a << 4 | b);
    }
    if (commas == 1) return most_send(0x0101, 0x82, 0x00, v[0], 6, 0, 1, 0, d, n);
    return most_send(v[0], v[1], v[2], v[3], v[4], v[5], 1, 0, d, n);
}

static void do_line(char *s, unsigned len)
{
    unsigned i = 0, cnt = 0, bad = 0;
    long t0;
    int w;
    if (len == 0 || s[0] == '#') return;
    /* the link may be down (MOST server restart): wait up to 2 s, then drop the batch */
    for (w = 0; w < 40 && !most_up(); ++w) usleep(50000);
    if (!most_up()) { ++fails; printf("[hudsendd] link down, batch dropped\n"); fflush(0); return; }
    t0 = now_ms();
    while (i < len) {
        unsigned j;
        while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r')) ++i;
        j = i;
        while (j < len && s[j] != ' ' && s[j] != '\t' && s[j] != '\r') ++j;
        if (j > i) {
            int rc;
            if (cnt && gap_us) usleep(gap_us);
            rc = send_token(s + i, j - i);
            ++cnt; ++msgs;
            if (rc != 0) { ++bad; ++fails; }
            if (verbose > 1 || rc != 0) printf("[hudsendd] %.*s -> rc %d\n", (int)(j - i > 40 ? 40 : j - i), s + i, rc);
        }
        i = j;
    }
    ++batches;
    if (verbose) printf("[hudsendd] batch %lu: %u msg, %u bad, %ld ms\n", batches, cnt, bad, now_ms() - t0);
    fflush(0);
}

int main(int argc, char **argv)
{
    const char *fifo = argc > 1 ? argv[1] : "/fs/ram3/hudsend.fifo";
    const char *pidf = argc > 2 ? argv[2] : "/fs/ram3/hudsend.pid";
    static char buf[32768];
    unsigned have = 0;
    int fd, w;
    char tmp[16];
    const char *e;
    long t0;

    if ((e = getenv("HUDSEND_GAP_US")) != 0) gap_us = (unsigned)strtoul(e, 0, 10);
    if ((e = getenv("HUDSEND_V")) != 0) verbose = (int)strtoul(e, 0, 10);
    most_verbose = verbose > 1 ? 2 : 1;

    unlink(fifo);
    if (mkfifo(fifo, 0666) != 0) { printf("[hudsendd] mkfifo %s failed\n", fifo); return 2; }
    /* read+write: the daemon is its own writer, so read() never sees end-of-file between hud-text writes */
    fd = open(fifo, O_RDWR);
    if (fd < 0) { printf("[hudsendd] open %s failed\n", fifo); return 2; }

    if (!most_open("NBTPROJ_HUDSEND")) { printf("[hudsendd] MOST open failed\n"); return 3; }
    t0 = now_ms();
    for (w = 0; w < 200 && !most_up(); ++w) usleep(50000);
    printf("[hudsendd] pid %d, link %s after %ld ms, device 0x%04X, fifo %s, gap %u us\n", getpid(),
           most_up() ? "UP" : "NOT up yet", now_ms() - t0, most_device(), fifo, gap_us);
    fflush(0);

    { int pf = open(pidf, O_WRONLY | O_CREAT | O_TRUNC, 0644), n;
      if (pf >= 0) { n = snprintf(tmp, sizeof tmp, "%d\n", getpid()); write(pf, tmp, (size_t)n); close(pf); } }

    for (;;) {
        ssize_t r = read(fd, buf + have, sizeof buf - 1 - have);
        unsigned i, start = 0;
        if (r <= 0) { usleep(100000); continue; }
        have += (unsigned)r;
        for (i = 0; i < have; ++i) {
            if (buf[i] != '\n') continue;
            buf[i] = 0;
            if (strcmp(buf + start, "#quit") == 0) {
                printf("[hudsendd] quit: %lu batches, %lu messages, %lu failed\n", batches, msgs, fails);
                fflush(0); unlink(fifo); unlink(pidf); exit(0);
            }
            do_line(buf + start, i - start);
            start = i + 1;
        }
        if (start) { for (i = start; i < have; ++i) buf[i - start] = buf[i]; have -= start; }
        else if (have >= sizeof buf - 1) { printf("[hudsendd] line too long, dropped\n"); fflush(0); have = 0; }
    }
}
