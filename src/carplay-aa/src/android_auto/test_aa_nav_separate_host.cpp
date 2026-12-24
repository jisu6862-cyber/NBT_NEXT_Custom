// Host test: "Separate navigation volume" in aa_media_out.cpp, as ../carplay/test_nav_separate_host.c.
#define NAV_MUSIC_FILE "/fs/ram3/navigation-music.test"
#define NAV_SHARED_FILE "/fs/ram3/navigation-volume-shared.test"
#define main aa_audio_main
#include "test_aa_audio_host.cpp"
#undef main
#include "../carplay/test_nav_separate.h"

static int f_open(void** h, const A2ICfg* c) { *h = w_open(c->channels == 2); return 0; }
static int f_close(void** h) { *h = 0; return 0; }
static int f_free(void* h) { return w_busy(h == w_buf[OUT_B8]); }
static int f_buffer(void* h, void** b, size_t* n) { *b = h; *n = 4096; return 0; }
static int f_write(void* h, const void* b, size_t n, uint32_t) {
    const unsigned ch = h == w_buf[OUT_B8] ? 2 : 8;
    w_took(h == w_buf[OUT_B8], (const short*)b, (unsigned)(n / 2 / ch), ch);
    return 0;
}
static const char* f_error(int) { return ""; }
static bool g_on = false;
static long long g_lastPromptMs = 0;

static void music() {
    pthread_mutex_lock(&g_mx);
    while (g_s[S_MEDIA].count < 48000 * 3 / 10) g_s[S_MEDIA].put(MUSIC, -MUSIC);
    pthread_mutex_unlock(&g_mx);
    if (g_on && w_now() - g_lastPromptMs > 40) { g_on = false; onState(8, false, 0, 0); }
}
static void prompt() {   // 10 ms, mono 48 kHz, as the phone sends it
    static int16_t pcm[480];
    for (int i = 0; i < 480; ++i) pcm[i] = PROMPT;
    g_lastPromptMs = w_now();
    if (!g_on) { g_on = true; onState(8, true, 48000, 1); }
    onAudio(8, (const uint8_t*)pcm, sizeof(pcm));
}
static void begin() {
    fresh();
    g_on = false;
    a_open = f_open; a_close = f_close; a_notify = f_free; a_getbuf = f_buffer; a_write = f_write; a_err = f_error;
    w_file("/fs/ram3/nbt-aa-source", "00f3\n");
    strcpy(g_main.endpoint, "input_multich_0"); g_main.multich = true;
    strcpy(g_prompt.endpoint, "input_stereo_3");
    g_navMusic = nav_music_read();
    g_stop = false; g_running = true;
    pthread_create(&g_mainThread, 0, mainWriter, 0);
    pthread_create(&g_promptThread, 0, promptWriter, 0);
}
static void end() {
    g_stop = true;
    pthread_join(g_mainThread, 0);
    pthread_join(g_promptThread, 0);
    closeOut(g_main);
    g_running = false;
}

int main() {
    mkdir("/fs", 0755); mkdir("/fs/ram3", 0755);
    w_tests(music, prompt, begin, end, 44100);
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
