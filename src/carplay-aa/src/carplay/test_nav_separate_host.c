/* Host test: "Separate navigation volume" in cp_audio.c, both output threads in real time against test_nav_separate.h.
 *   gcc -std=gnu99 -O2 -w -Isrc/carplay src/carplay/test_nav_separate_host.c -lpthread -lm -o t */
#define NAV_MUSIC_FILE "/fs/ram3/navigation-music.test"
#define NAV_SHARED_FILE "/fs/ram3/navigation-volume-shared.test"
#define TEST_OWN_SYSTEM
#define main audio_rate_main
#include "test_audio_rate_host.c"
#undef main
#include "test_nav_separate.h"

long long ms_now(void) { return w_now(); }
void sleep_ms(unsigned ms) { usleep(ms * 1000); }
int file_read(const char* path, void* buf, unsigned size) { (void)path; (void)buf; (void)size; return -1; }
void flag_clear(const char* path) { remove(path); }
void flag_set(const char* path, const char* text) { w_file(path, text ? text : "\n"); }

static int f_open(void** h, const struct a2i_config* c) { *h = w_open(c->channels == 2); return 0; }
static int f_close(void** h) { *h = 0; return 0; }
static int f_free(void* h) { return w_busy(h == w_buf[OUT_B8]); }
static int f_buffer(void* h, void** b, size_t* n) { *b = h; *n = 4096; return 0; }
static int f_write(void* h, const void* b, size_t n, uint32_t x)
{
    const unsigned ch = h == w_buf[OUT_B8] ? 2 : 8;
    (void)x;
    w_took(h == w_buf[OUT_B8], (const short*)b, (unsigned)(n / 2 / ch), ch);
    return 0;
}
static const char* f_error(int e) { (void)e; return ""; }

static void music(void)
{
    pthread_mutex_lock(&g_m);
    while (g_q[Q_MEDIA].count < 44100 * 3 / 10) q_push(&g_q[Q_MEDIA], MUSIC, -MUSIC);
    pthread_mutex_unlock(&g_m);
}
static void prompt(void)   /* as stream_audio's end */
{
    int i;
    pthread_mutex_lock(&g_m);
    for (i = 0; i < 441; ++i) q_push(&g_q[Q_PROMPT], PROMPT, PROMPT);
    g_q[Q_PROMPT].last_in = ms_now();
    prompt_began(1);
    g_prompt_nav = 1;
    pthread_mutex_unlock(&g_m);
}
static void start(void)
{
    fresh(MULTI_RATE);
    g_a2i.open = f_open; g_a2i.close = f_close; g_a2i.notification = f_free; g_a2i.buffer = f_buffer;
    g_a2i.write = f_write; g_a2i.error = f_error;
    g_opt.aux_source = -1;   /* file_read above: the source is "unknown", taken as ours */
    strcpy(g_main.endpoint, "input_multich_0"); g_main.multich = 1;
    strcpy(g_prompt.endpoint, "input_stereo_3");
    g_nav_music = nav_music_read();
    g_audio_stop = 0;
    pthread_create(&g_main_thread, 0, main_thread, 0);
    pthread_create(&g_prompt_thread, 0, prompt_thread, 0);
}
static void stop(void)
{
    g_audio_stop = 1;
    pthread_join(g_main_thread, 0);
    pthread_join(g_prompt_thread, 0);
    out_close(&g_main);
}

int main(void)
{
    mkdir("/fs", 0755); mkdir("/fs/ram3", 0755);
    w_tests(music, prompt, start, stop, 44100);
    check(nav_music_comp(40, -1) == 1.0 && nav_music_comp(0, 30) == 0.0 && nav_over_level(0.3, nav_music_comp(60, 30)) == 1.0,
          "levels: unknown = as it is, muted entertainment = no music, never above the phone's level");
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
