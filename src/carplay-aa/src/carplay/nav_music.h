/* nav_music.h: how loud the phone's music stays under a navigation prompt (user 2026-12-23), shared by nbt_carplay
 * (cp_audio.c) and oneplus_native (../android_auto/aa_media_out.cpp), so both follow the one setting.
 *
 * Advanced > "Music volume during navigation": 100 / 70 / 50 / 30 % or mute, the next at each press, package file navigation-music ("100", "70",
 * "50", "mute"; no file = 30, the default), read once a second. Only for navigation prompts: Siri, the Assistant,
 * ringtones and system sounds lower the music to NAV_MUSIC_OTHER as before. It replaces the checkbox "Always mute audio
 * when announcing navigation" (prompts-mute, over the car's connection b8). While another car source plays (radio,
 * Bluetooth) the prompts still go over b8 and the car itself decides about its own music.
 *
 * With the music kept up, music + prompt can go past 16 bits: sum_limit() turns the sum down for that moment instead
 * of cutting its peaks. As long as nothing is over, every sample passes unchanged. C99 and C++98. */
#ifndef NAV_MUSIC_H
#define NAV_MUSIC_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef NAV_MUSIC_FILE
#define NAV_MUSIC_FILE "/var/opt/hmi/data/rw/NbtAndroidAutoRT/navigation-music"
#endif
#define NAV_MUSIC_DEFAULT 30   /* per cent */
#define NAV_MUSIC_OTHER 0.25   /* Siri, ringtone, system sounds: about -12 dB */

/* the setting in per cent, 0 = mute; anything that is not one of the choices counts as the default */
static int nav_music_read(void)
{
    char b[16] = {0};
    int v = NAV_MUSIC_DEFAULT;
    FILE* f = fopen(NAV_MUSIC_FILE, "r");
    if (!f)
        return v;
    if (fgets(b, sizeof(b), f)) {
        if (!strncmp(b, "mute", 4))
            v = 0;
        else {
            const int n = atoi(b);
            if (n == 100 || n == 70 || n == 50 || n == 30)
                v = n;
        }
    }
    fclose(f);
    return v;
}

/* one sample of the way to the level wanted: down in 50 ms at most, up in 0.5 s, ending on it exactly */
static double nav_music_step(double level, double want)
{
    if (level > want) {
        level -= 1.0 / 2400;
        if (level < want)
            level = want;
    } else if (level < want) {
        level += 1.0 / 24000;
        if (level > want)
            level = want;
    }
    return level;
}

/* "Separate navigation volume" (Advanced, user 2026-12-23; on unless NAV_SHARED_FILE is there): a navigation prompt goes
 * over the car's connection b8 also while our own source plays, as it does over the radio. b8 has a volume of its own in
 * the amplifier (NBT-AAD's car notes: 20/00 C08's fourth byte, the lowest level, is 25 for navigation and the browser
 * source, 0 for entertainment), so the volume knob during a prompt sets the prompt's and otherwise the music's. The
 * amplifier mutes our source under b8, so the music is mixed into b8 meanwhile; as it then plays at b8's volume,
 * nav_music_comp() takes the difference of the two levels out again. nbt_knob writes both to NAV_LEVELS_FILE.
 * CAR-INPUT(nav-volume-curve): NAV_STEP_GAIN, the amplifier's curve per level of 100, is an estimate (0.6 dB). */
#ifndef NAV_SHARED_FILE
#define NAV_SHARED_FILE "/var/opt/hmi/data/rw/NbtAndroidAutoRT/navigation-volume-shared"
#endif
#ifndef NAV_LEVELS_FILE
#define NAV_LEVELS_FILE "/fs/ram3/nbt-aa-levels"   /* "<entertainment> <navigation>", -1 = not known */
#endif
#define NAV_STEP_GAIN 0.933254   /* -0.6 dB */
#define NAV_OVER_WAIT_MS 1000    /* b8 not built by then: the prompts are mixed into the music as before */

static int nav_separate(void) { return access(NAV_SHARED_FILE, F_OK) != 0; }

/* what the music is multiplied by at navigation's volume to sound as at its own; entertainment 0 (muted) = 0 */
static double nav_music_comp(int entertainment, int navigation)
{
    double g = 1.0;
    int d = navigation - entertainment;
    if (entertainment < 0 || navigation < 0)
        return 1.0;
    if (entertainment == 0)
        return 0.0;
    for (; d > 0; --d)
        g *= NAV_STEP_GAIN;
    for (; d < 0; ++d)
        g /= NAV_STEP_GAIN;
    return g;
}

static double nav_comp_read(void)
{
    int e = -1, n = -1;
    FILE* f = fopen(NAV_LEVELS_FILE, "r");
    if (f) {
        if (fscanf(f, "%d %d", &e, &n) != 2)
            e = n = -1;
        fclose(f);
    }
    return nav_music_comp(e, n);
}

/* the music's level on b8: never above what the phone sent */
static double nav_over_level(double under, double comp)
{
    const double g = under * comp;
    return g > 1.0 ? 1.0 : g;
}

/* *peak: 0 at the start; the loudest sample lately while the sum is over 16 bits (falls back within 0.2 s or so) */
static void sum_limit(double* peak, int* l, int* r)
{
    const int al = *l < 0 ? -(*l + 1) : *l, ar = *r < 0 ? -(*r + 1) : *r, a = al > ar ? al : ar;   /* -32768 fits */
    double g;
    if (a <= 32767 && *peak == 0.0)
        return;
    *peak *= 1.0 - 1.0 / 9600;
    if (a > *peak)
        *peak = a;
    if (*peak <= 32767.0) {
        *peak = 0.0;
        return;
    }
    g = 32767.0 / *peak;
    *l = (int)(*l * g);
    *r = (int)(*r * g);
}

#endif
