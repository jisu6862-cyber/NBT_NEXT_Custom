/* The car for the "Separate navigation volume" tests (nav_music.h, 2026-12-23), for cp_audio.c and aa_media_out.cpp in
 * real time: nbt_knob (b8 built 100 ms after the request file, gone after it goes), both A2I outputs (kept as levels
 * per 10 ms) and the volume levels. Music is (+M, -M) and the prompt (+P, +P), so both can be told apart. */
#include <pthread.h>
#include <sys/stat.h>
#include <time.h>
#define MUSIC 10000
#define PROMPT 5000
#define SLOTS 1000
enum { OUT_MAIN, OUT_B8 };
static double w_music[2][SLOTS], w_prompt[2][SLOTS];
static unsigned w_n[2][SLOTS];
static unsigned char w_built[SLOTS];
static long long w_t0;
static volatile int w_stop, w_refuse;
static char w_buf[2][65536];
static double w_fed[2];           /* ms of sound handed over since the output opened */
static long long w_opened[2];

static long long w_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
static int w_slot(void)
{
    const long long s = (w_now() - w_t0) / 10;
    return s < 0 ? 0 : s >= SLOTS ? SLOTS - 1 : (int)s;
}
static void w_file(const char* path, const char* text)
{
    FILE* f;
    if (!text) { remove(path); return; }
    f = fopen(path, "w");
    if (f) { fputs(text, f); fclose(f); }
}
static void w_wait(int ms) { while (w_now() - w_t0 < ms) usleep(3000); }

static void* w_knob(void* arg)
{
    int built = 0;
    (void)arg;
    while (!w_stop) {
        const int want = access("/fs/ram3/nbt-aa-prompt", F_OK) == 0;
        if (want && !built && !w_refuse) { usleep(100000); built = 1; w_file("/fs/ram3/nbt-aa-prompt-ready", "\n"); }
        else if (!want && built) { built = 0; remove("/fs/ram3/nbt-aa-prompt-ready"); }
        w_built[w_slot()] = 1 + built;
        usleep(5000);
    }
    remove("/fs/ram3/nbt-aa-prompt-ready");
    return 0;
}
static void* w_open(int out) { w_fed[out] = 0; w_opened[out] = w_now(); return w_buf[out]; }
/* the amplifier takes sound at its own speed, 64 ms ahead at most: 0 = a buffer is free */
static int w_busy(int out) { return w_fed[out] > w_now() - w_opened[out] + 64; }
static void w_took(int out, const short* p, unsigned frames, unsigned ch)
{
    const int s = w_slot();
    unsigned i;
    for (i = 0; i < frames; ++i) {
        w_music[out][s] += (p[i * ch] - p[i * ch + 1]) / 2.0 / MUSIC;
        w_prompt[out][s] += (p[i * ch] + p[i * ch + 1]) / 2.0 / PROMPT;
    }
    w_n[out][s] += frames;
    w_fed[out] += frames * 1000.0 / (ch == 2 ? 48000 : 44100);
}
/* the mean level from .. to (ms) */
static double w_level(double a[SLOTS], unsigned n[SLOTS], int from, int to)
{
    double v = 0;
    unsigned c = 0;
    int i;
    for (i = from / 10; i < to / 10; ++i) { v += a[i]; c += n[i]; }
    return c ? v / c : -1;
}
static double w_seconds(double a[SLOTS], double rate)
{
    double v = 0;
    int i;
    for (i = 0; i < SLOTS; ++i) v += a[i];
    return v / rate;
}
/* the longest run (ms) without music in what the amplifier plays: b8 while it is built, else ours. A package is 21 ms
 * (b8) or 6 ms (ours) long, so slots without one take no part */
static int w_gap(int from, int to)
{
    int i, run = 0, best = 0, b = 0;
    for (i = from / 10; i < to / 10; ++i) {
        if (w_built[i]) b = w_built[i] - 1;
        if (!w_n[b][i]) { if (run) ++run; continue; }
        if (w_music[b][i] / w_n[b][i] < 0.05) ++run; else run = 0;
        if (run > best) best = run;
    }
    return best * 10;
}
static void w_reset(void)
{
    memset(w_music, 0, sizeof(w_music)); memset(w_prompt, 0, sizeof(w_prompt));
    memset(w_n, 0, sizeof(w_n)); memset(w_built, 0, sizeof(w_built));
    remove("/fs/ram3/nbt-aa-prompt"); remove("/fs/ram3/nbt-aa-prompt-ready");
    w_stop = 0;
    w_t0 = w_now();
}

/* one run. p_music: keeps the music queue filled; p_prompt: 10 ms of a navigation prompt; p_start / p_stop: the
 * program's threads. Prompt 1.5 .. 3.5 s, the second (if any) for 1 s; navigation 10 levels louder from 2.5 s */
static void w_run(void (*p_music)(void), void (*p_prompt)(void), void (*p_start)(void), void (*p_stop)(void), int length,
                  int second)
{
    pthread_t k;
    int t;
    w_reset();
    pthread_create(&k, 0, w_knob, 0);
    p_start();
    for (t = 0; t < length; t += 10) {
        p_music();
        if ((t >= 1500 && t < 3500) || (second && t >= second && t < second + 1000)) p_prompt();
        if (t == 2500) w_file(NAV_LEVELS_FILE, "40 50\n");
        w_wait(t + 10);
    }
    p_stop();
    w_stop = 1;
    pthread_join(k, 0);
}

static void w_tests(void (*m)(void), void (*p)(void), void (*start)(void), void (*stop)(void), double main_rate)
{
    char what[200];
    double a, b, c, d;
    int g;
    w_file(NAV_MUSIC_FILE, "50\n");
    /* 1: over b8 */
    w_file(NAV_SHARED_FILE, 0); w_file(NAV_LEVELS_FILE, "40 40\n");
    w_run(m, p, start, stop, 6000, 0);
    a = w_seconds(w_prompt[OUT_MAIN], main_rate); b = w_seconds(w_prompt[OUT_B8], 48000);
    snprintf(what, sizeof(what), "separate: the prompt is on b8 only (%.2f s of 2.00 there, %.2f s on ours)", b, a);
    check(a == 0.0 && b > 1.9 && b < 2.05, what);
    a = w_level(w_music[OUT_B8], w_n[OUT_B8], 2100, 2450); b = w_level(w_music[OUT_B8], w_n[OUT_B8], 2900, 3400);
    snprintf(what, sizeof(what), "separate: music at %.3f with equal volumes, %.3f once navigation is 10 louder (0.5 x 0.501)", a, b);
    check(fabs(a - 0.5) < 0.01 && fabs(b - 0.2506) < 0.01, what);
    c = w_level(w_music[OUT_MAIN], w_n[OUT_MAIN], 2100, 3400); d = w_level(w_music[OUT_MAIN], w_n[OUT_MAIN], 5300, 5900);
    snprintf(what, sizeof(what), "separate: our own output silent meanwhile (%.3f), all music back after it (%.3f)", c, d);
    check(fabs(c) < 0.001 && fabs(d - 1.0) < 0.001 && access("/fs/ram3/nbt-aa-prompt", F_OK) != 0, what);
    g = w_gap(1000, 5900);
    snprintf(what, sizeof(what), "separate: the longest hole in the music is %d ms", g);
    check(g <= 160, what);
    /* 2: the car does not take b8 */
    w_refuse = 1;
    w_run(m, p, start, stop, 8000, 5500);
    w_refuse = 0;
    a = w_seconds(w_prompt[OUT_MAIN], main_rate); b = w_level(w_prompt[OUT_MAIN], w_n[OUT_MAIN], 5700, 6400);
    snprintf(what, sizeof(what), "b8 refused: both prompts mixed on ours (%.2f s of 3.00), the second at once (%.3f)", a, b);
    check(a > 2.8 && b > 0.95, what);
    c = w_level(w_music[OUT_MAIN], w_n[OUT_MAIN], 5900, 6400);
    snprintf(what, sizeof(what), "b8 refused: music at %.3f under the second prompt", c);
    check(fabs(c - 0.5) < 0.01, what);
    /* 3: switched off */
    w_file(NAV_SHARED_FILE, "");
    w_run(m, p, start, stop, 4500, 0);
    a = w_seconds(w_prompt[OUT_MAIN], main_rate); b = w_seconds(w_prompt[OUT_B8], 48000);
    c = w_level(w_music[OUT_MAIN], w_n[OUT_MAIN], 2100, 3400);
    snprintf(what, sizeof(what), "switched off: mixed as before (%.2f s on ours, %.2f on b8, music at %.3f)", a, b, c);
    check(a > 1.9 && b == 0.0 && fabs(c - 0.5) < 0.01, what);
    w_file(NAV_SHARED_FILE, 0); w_file(NAV_LEVELS_FILE, 0); w_file(NAV_MUSIC_FILE, 0);
}
