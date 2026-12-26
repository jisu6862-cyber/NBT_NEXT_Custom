// Host test: the music over b8 (NBT_AA_MUSIC_B8, a head unit that refuses f3 and f6) in aa_media_out.cpp.
#define NAV_MUSIC_FILE "/fs/ram3/navigation-music.test"
#define NAV_SHARED_FILE "/fs/ram3/navigation-volume-shared.test"
#define main aa_audio_main
#include "test_aa_audio_host.cpp"
#undef main
#include <sys/stat.h>
static short bufs[2][2048];                   // 0 main, 1 b8
static volatile int peak[2]; static long long due[2];
static volatile bool grant = true, over = false;
static int n = 0, bad = 0;
static void is(bool ok, const char* what) { ++n; if (!ok) ++bad; printf("%s  %s\n", ok ? "ok" : "FAIL", what); }
static int f_open(void** h, const A2ICfg* c) { const int k = strstr(c->endpoint_name, "stereo_3") != 0; due[k] = 0; *h = bufs[k]; return 0; }
static int f_close(void** h) { *h = 0; return 0; }
static int f_free(void* h) { return nowMs() >= due[h == bufs[1]] ? 0 : 1; }
static int f_buffer(void* h, void** b, size_t* z) { *b = h; *z = 4096; return 0; }
static int f_write(void* h, const void* b, size_t z, uint32_t) {
    const int k = h == bufs[1]; const short* p = (const short*)b; int m = 0;
    for (size_t i = 0; i < z / 2; ++i) { const int a = p[i] < 0 ? -p[i] : p[i]; if (a > m) m = a; }
    if (m > peak[k]) peak[k] = m;
    due[k] = nowMs() + 21;
    return 0;
}
static const char* f_error(int) { return ""; }
static void* knob(void*) {                    // nbt_knob: b8 70 ms after the request, gone with it
    long long since = 0;
    while (!over) {
        if (access(kPromptReq, F_OK) == 0) {
            if (!since) since = nowMs();
            if (grant && nowMs() - since > 70 && access(kPromptReady, F_OK) != 0) if (FILE* f = fopen(kPromptReady, "w")) fclose(f);
        } else { since = 0; unlink(kPromptReady); }
        usleep(10000);
    }
    return 0;
}
static void source(const char* t) { FILE* f = fopen("/fs/ram3/nbt-aa-source.t", "w"); fputs(t, f); fclose(f); rename("/fs/ram3/nbt-aa-source.t", kSourceFile); }
// ms of time; what comes from the phone meanwhile
static void go(int ms, bool music, bool guide = false) {
    static int16_t m[960 * 2], g[960];
    for (int i = 0; i < 960; ++i) { m[2 * i] = 8000; m[2 * i + 1] = -8000; g[i] = 3000; }
    const long long t0 = nowMs();
    for (int k = 0; nowMs() - t0 < ms; ++k) {
        if (music) onAudio(9, (uint8_t*)m, sizeof m);
        if (guide) onAudio(8, (uint8_t*)g, sizeof g);
        const long long w = t0 + (k + 1) * 20 - nowMs();
        if (w > 0) usleep(w * 1000);
    }
}
static void clear() { peak[0] = peak[1] = 0; }
static bool b8() { return access(kPromptReq, F_OK) == 0; }
int main() {
    mkdir("/fs", 0755); mkdir("/fs/ram3", 0755);
    fresh();
    unlink(kPromptReq); unlink(kPromptReady); unlink(kVoice);
    a_open = f_open; a_close = f_close; a_notify = f_free; a_getbuf = f_buffer; a_write = f_write; a_err = f_error;
    source("0001\n");
    strcpy(g_main.endpoint, "input_stereo_1"); g_main.multich = false; openOut(g_main);
    strcpy(g_prompt.endpoint, "input_stereo_3");
    g_aaSource = 0xf6; g_navMusic = 50; g_musicB8 = true; g_stop = false; g_running = true;
    pthread_t k; pthread_create(&k, 0, knob, 0);
    pthread_create(&g_mainThread, 0, mainWriter, 0); pthread_create(&g_promptThread, 0, promptWriter, 0);
    go(1200, false); is(!b8(), "radio, no music: b8 stays away");
    go(700, true); clear(); go(600, true); is(b8() && peak[1] > 7500 && peak[0] < 300, "music: all of it over b8");
    go(700, true, true); clear(); go(700, true, true); is(peak[1] > 6300 && peak[1] < 7800 && peak[0] < 300, "guidance over music at 50 %, both over b8");
    go(1000, false); is(b8(), "a gap of 1 s between two songs: b8 stays");
    go(600, true); clear(); go(400, true); is(peak[1] > 7500, "the music is back at its own level");
    go(3200, false); is(!b8() && !g_prompt.h, "music stopped: b8 given back, the radio plays");
    go(700, true); is(b8(), "music again: b8 again");
    source("0002\n"); go(1500, true); is(!b8(), "the driver picks another source: the music leaves b8");
    go(1500, true); is(!b8(), "... and stays away while it goes on");
    go(1800, false); go(700, true); is(b8(), "... until it stopped once and starts again");
    go(3200, false);
    go(900, false, true); is(b8(), "guidance alone still gets b8"); go(1500, false); is(!b8(), "... and gives it back");
    grant = false; go(4000, true); is(!b8(), "b8 refused: given up"); clear(); go(500, true); is(!b8() && peak[0] > 7000, "... the music runs on into the main output, no stall");
    grant = true; go(3500, false);
    source("00f6\n"); go(300, false); go(700, true); clear(); go(500, true); is(!b8() && peak[0] > 7000, "a head unit that takes the source: main output");
    go(3000, false); source("0001\n"); g_musicB8 = false; go(900, false); go(1500, true); is(!b8(), "switched off: as before");
    g_stop = true; pthread_join(g_mainThread, 0); pthread_join(g_promptThread, 0); over = true; pthread_join(k, 0);
    printf("%d checks, %d failed\n", n, bad);
    return bad != 0;
}