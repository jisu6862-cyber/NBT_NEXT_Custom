/* Host test: the music under a navigation prompt (nav_music.h, 2026-12-23) in cp_audio.c's mix, for every choice of
 * "Music volume during navigation"; Siri / the ringtone as before; the sum never cut, and untouched when not over.
 *   gcc -std=gnu99 -O2 -w -Isrc/carplay src/carplay/test_nav_music_host.c -lpthread -lm -o test_nav_music */
#define NAV_MUSIC_FILE "navigation-music.test"
#define main audio_rate_main
#include "test_audio_rate_host.c"
#undef main

static void setting(const char* text)
{
    FILE* f;
    if (!text) { remove(NAV_MUSIC_FILE); return; }
    f = fopen(NAV_MUSIC_FILE, "w");
    fputs(text, f);
    fclose(f);
}

/* 1 s of a constant music level under a silent prompt; the music's level at its end, then 1 s later */
static void levels(int nav, int music, int prompt, double* under, double* after, int* peak)
{
    static short out[2 * 44100];
    unsigned i;
    fresh(MULTI_RATE);
    g_sum_peak = 0.0;
    g_prompt_nav = nav;
    g_nav_music = nav_music_read();
    for (i = 0; i < 2 * 44100; ++i)
        q_push(&g_q[Q_MEDIA], music, -music);
    for (i = 0; i < 44100; ++i)
        q_push(&g_q[Q_PROMPT], prompt, prompt);
    mix_main(out, 44100);
    *under = (out[2 * 44000] - out[2 * 44000 + 1]) / 2.0 / music;
    *peak = 0;
    for (i = 0; i < 2 * 44100; ++i)
        if (abs(out[i]) > *peak) *peak = abs(out[i]);
    mix_main(out, 44100);
    *after = (double)out[2 * 44000] / music;
}

int main(void)
{
    static const struct { const char* text; double want; } c[] = {
        {0, 0.30}, {"100\n", 1.0}, {"70\n", 0.70}, {"50\n", 0.50}, {"30\n", 0.30}, {"mute\n", 0.0}, {"12\n", 0.30}, {"", 0.30}};
    unsigned i;
    char what[160];
    for (i = 0; i < sizeof(c) / sizeof(c[0]); ++i) {
        double u, a;
        int peak;
        setting(c[i].text);
        levels(1, 10000, 0, &u, &a, &peak);
        snprintf(what, sizeof(what), "navigation, setting %.4s: music at %.3f under the prompt, %.3f after it",
                 c[i].text ? c[i].text : "none", u, a);
        check(fabs(u - c[i].want) < 0.001 && a == 1.0, what);
        levels(0, 10000, 0, &u, &a, &peak);
        snprintf(what, sizeof(what), "Siri / ringtone, setting %.4s: music at %.3f, %.3f after it",
                 c[i].text ? c[i].text : "none", u, a);
        check(fabs(u - 0.25) < 0.001 && a == 1.0, what);
    }
    {   /* loud music kept at 100 % and a loud prompt: turned down together, not cut */
        double u, a;
        int peak;
        setting("100\n");
        levels(1, 30000, 20000, &u, &a, &peak);
        snprintf(what, sizeof(what), "100 %%, 30000 + 20000: peak %d, the sum turned down to x%.3f (not cut), after it x%.3f", peak, u, a);
        check(peak <= 32767 && fabs(u - 32767.0 / 50000) < 0.01 && a == 1.0 && g_sum_peak == 0.0, what);
        levels(1, 15000, 15000, &u, &a, &peak);
        check(peak == 30000 && u == 1.0, "100 %, 15000 + 15000: fits, nothing changed");
    }
    setting(0);
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
