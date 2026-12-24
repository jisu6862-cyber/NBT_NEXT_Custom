// Host test: the music under Android Auto's guidance (../carplay/nav_music.h, 2026-12-23) in mixMain, for every choice.
//   g++ -O2 -w -Isrc/android_auto src/android_auto/test_aa_nav_music_host.cpp -lpthread -lm -o test_aa_nav_music
#define NAV_MUSIC_FILE "navigation-music.test"
#define main aa_audio_main
#include "test_aa_audio_host.cpp"
#undef main

static void setting(const char* text) {
    if (!text) { remove(NAV_MUSIC_FILE); return; }
    FILE* f = fopen(NAV_MUSIC_FILE, "w"); fputs(text, f); fclose(f);
}

static double under(bool guide, bool system, bool voice, int music, int prompt, double* after, int* peak) {
    static int16_t out[2 * 48000];
    fresh();
    g_sumPeak = 0.0;
    g_navMusic = nav_music_read();
    g_voiceNow = voice;
    for (unsigned i = 0; i < 95000; ++i) g_s[S_MEDIA].put(music, -music);
    for (unsigned i = 0; i < 48000; ++i) {
        if (guide) g_s[S_GUIDE].put(prompt, prompt);
        if (system) g_s[S_SYSTEM].put(prompt, prompt);
    }
    g_s[S_MEDIA].waiting = false;
    mixMain(out, 48000);
    const double u = (out[2 * 47900] - out[2 * 47900 + 1]) / 2.0 / music;
    *peak = 0;
    for (unsigned i = 0; i < 2 * 48000; ++i) if (abs(out[i]) > *peak) *peak = abs(out[i]);
    mixMain(out, 46000);
    *after = (double)out[2 * 45900] / music;
    return u;
}

int main() {
    static const struct { const char* text; double want; } c[] = {
        {0, 0.30}, {"100\n", 1.0}, {"70\n", 0.70}, {"50\n", 0.50}, {"30\n", 0.30}, {"mute\n", 0.0}};
    char what[160];
    double a; int peak;
    for (unsigned i = 0; i < sizeof(c) / sizeof(c[0]); ++i) {
        const char* t = c[i].text ? c[i].text : "none";
        setting(c[i].text);
        double u = under(true, false, false, 10000, 0, &a, &peak);
        snprintf(what, sizeof(what), "guidance, setting %.4s: music at %.3f, %.3f after it", t, u, a);
        check(fabs(u - c[i].want) < 0.001 && a == 1.0, what);
        u = under(false, true, false, 10000, 0, &a, &peak);
        snprintf(what, sizeof(what), "system sound, setting %.4s: music at %.3f, %.3f after it", t, u, a);
        check(fabs(u - 0.25) < 0.001 && a == 1.0, what);
        u = under(true, false, true, 10000, 0, &a, &peak);
        snprintf(what, sizeof(what), "Assistant, setting %.4s: music at %.3f, %.3f after it", t, u, a);
        check(fabs(u - 0.25) < 0.001 && a == 1.0, what);
    }
    setting("100\n");
    double u = under(true, false, false, 30000, 20000, &a, &peak);
    snprintf(what, sizeof(what), "100 %%, 30000 + 20000: peak %d, the sum turned down to x%.3f, after it x%.3f", peak, u, a);
    check(peak <= 32767 && fabs(u - 32767.0 / 50000) < 0.01 && a == 1.0, what);
    setting(0);
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
