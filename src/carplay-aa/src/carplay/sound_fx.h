/* sound_fx.h - a 10-band equalizer, a space effect and a look-ahead limiter for the phone's music (own code, 2026-12-16).
 * Used by cp_audio.c (CarPlay, C) and aa_media_out.cpp (Android Auto, C++): only the music goes through it, not the
 * navigation prompts and not calls. The iDrive app "음향 효과" (nbt_aa\idrive-sound) writes the settings.
 *
 * Settings, one line:  v1 <on 0/1> <preset> <space> <10 bands of the driver's own setting, dB -12 .. 12>
 *   /fs/ram3/nbt-sound-fx while the head unit runs, else /var/opt/hmi/data/rw/NbtSound/config; neither: off.
 * Off (or nothing set): sfx_active() is 0 and the caller leaves every sample as it came.
 *
 * Threads: sfx_poll() (the program's 50 ms thread) reads the files and computes a plan; the caller copies it into the
 * effect with sfx_set() under the mixer's own lock; sfx_run() is the audio thread, under the same lock. */
#ifndef SOUND_FX_H
#define SOUND_FX_H
#include <math.h>
#include <stdio.h>
#include <string.h>

#define SFX_LIVE "/fs/ram3/nbt-sound-fx"
#define SFX_FILE "/var/opt/hmi/data/rw/NbtSound/config"
enum { SFX_BANDS = 10, SFX_PRESETS = 7, SFX_OWN = 6, SFX_SPACES = 4, SFX_MAX_DB = 12 };
enum { SFX_LOOK = 128, SFX_LINES = 8, SFX_LINE = 4096, SFX_PRE = 2048, SFX_DIFF = 1024 };

static const double k_sfx_hz[SFX_BANDS] = {31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
/* as it comes, more bass, clear voices, lively, soft, low volume, the driver's own (from the settings) */
static const signed char k_sfx_preset[SFX_PRESETS][SFX_BANDS] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},    {5, 6, 4, 1, 0, 0, 0, 0, 1, 1},     {-2, -1, 0, -1, 1, 3, 4, 3, 2, 1},
    {4, 5, 3, 0, -1, -1, 1, 3, 4, 4},  {2, 2, 1, 0, 0, 0, -1, -2, -2, -2}, {6, 5, 3, 0, -1, 0, 0, 2, 4, 5},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
/* off, wide, live cafe, concert hall: side level above 250 Hz, reverb level, its length (s), start (ms), line scale, damping */
struct sfx_space { double side, wet, rt, pre_ms, scale, damp; };
static const struct sfx_space k_sfx_space[SFX_SPACES] = {
    {1.0, 0, 0, 0, 0, 0}, {1.7, 0, 0, 0, 0, 0}, {1.25, 0.20, 0.6, 8, 0.45, 0.45}, {1.2, 0.26, 1.9, 25, 1.0, 0.30}};

struct sfx_set_ { int on, preset, space, own[SFX_BANDS]; };
static int sfx_clip(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
/* 1 = understood */
static int sfx_parse(const char* s, struct sfx_set_* o)
{
    int i, n = 0;
    memset(o, 0, sizeof(*o));
    if (sscanf(s, "v1 %d %d %d%n", &o->on, &o->preset, &o->space, &n) != 3 || !n) { o->on = o->preset = o->space = 0; return 0; }
    for (i = 0; i < SFX_BANDS; ++i) {
        int k = 0;
        s += n;
        if (sscanf(s, "%d%n", &o->own[i], &k) != 1) { o->own[i] = 0; break; }
        n = k;
        o->own[i] = sfx_clip(o->own[i], -SFX_MAX_DB, SFX_MAX_DB);
    }
    o->on = o->on == 1;
    if (o->preset < 0 || o->preset >= SFX_PRESETS) o->preset = 0;
    if (o->space < 0 || o->space >= SFX_SPACES) o->space = 0;
    return 1;
}
static int sfx_band(const struct sfx_set_* s, int i) { return s->preset == SFX_OWN ? s->own[i] : k_sfx_preset[s->preset][i]; }

/* what the audio thread needs of a setting */
struct sfx_plan { int on, space, n; double pre, c[SFX_BANDS][5]; };   /* c: b0 b1 b2 a1 a2 */

static void sfx_make_plan(const struct sfx_set_* s, double rate, struct sfx_plan* p)
{
    const double pi = 3.14159265358979323846;
    double top = 0;
    int i, k;
    memset(p, 0, sizeof(*p));
    p->pre = 1;
    p->space = s->on ? s->space : 0;
    for (i = 0; s->on && i < SFX_BANDS; ++i) {
        const int db = sfx_band(s, i);
        double a, w, al, cs, d;
        if (!db) continue;
        a = pow(10.0, db / 40.0);   /* a peaking filter, an octave wide (Audio EQ Cookbook) */
        w = 2 * pi * k_sfx_hz[i] / rate;
        al = sin(w) / (2 * 1.41);
        cs = cos(w);
        d = 1 + al / a;
        p->c[p->n][0] = (1 + al * a) / d;
        p->c[p->n][1] = p->c[p->n][3] = -2 * cs / d;
        p->c[p->n][2] = (1 - al * a) / d;
        p->c[p->n][4] = (1 - al / a) / d;
        ++p->n;
    }
    for (k = 0; p->n && k < 120; ++k) {   /* the highest point of the whole curve, 20 Hz .. 20 kHz */
        const double w = 2 * pi * 20.0 * pow(1000.0, k / 119.0) / rate, c1 = cos(w), s1 = sin(w), c2 = cos(2 * w), s2 = sin(2 * w);
        double g = 0;
        for (i = 0; i < p->n; ++i) {
            const double* c = p->c[i];
            const double nr = c[0] + c[1] * c1 + c[2] * c2, ni = c[1] * s1 + c[2] * s2;
            const double dr = 1 + c[3] * c1 + c[4] * c2, di = c[3] * s1 + c[4] * s2;
            g += 10 * log10((nr * nr + ni * ni) / (dr * dr + di * di));
        }
        if (g > top) top = g;
    }
    p->pre = pow(10.0, -0.7 * top / 20);   /* most of the room the curve needs; the limiter takes the rest */
    p->on = p->n || p->space;
}

struct sfx {
    double rate;
    int inited;
    struct sfx_plan plan[2];         /* [cur]: what is heard; the other one fades in */
    int cur, fading, waiting;        /* waiting: next holds a newer plan, taken when nothing fades */
    struct sfx_plan next;
    double z[2][SFX_BANDS][4];
    double fade, wet_all;            /* 0 .. 1: from plan[cur] to the other one; 0 .. 1: effect off .. on */
    /* space */
    int space;                       /* the one the reverb runs with */
    double side, wet, hp, hpk, hl, hr, hk;
    float line[SFX_LINES][SFX_LINE], pre[SFX_PRE], diff[2][SFX_DIFF];
    double lp[SFX_LINES], lg[SFX_LINES];
    int len[SFX_LINES], pre_len, dlen[2];
    unsigned at;
    int dirty;                       /* the reverb holds sound */
    /* limiter */
    double dl[SFX_LOOK], dr[SFX_LOOK], box[SFX_LOOK], sum, env;
    double qv[SFX_LOOK + 2];         /* the smallest gain of the last SFX_LOOK + 1 samples: values and times, rising */
    unsigned qt[SFX_LOOK + 2], qh, qn, t;
    unsigned noise;
};

static void sfx_init(struct sfx* f, double rate)
{
    int i;
    memset(f, 0, sizeof(*f));
    f->rate = rate;
    f->side = 1;
    f->env = 1;
    for (i = 0; i < SFX_LOOK; ++i) f->box[i] = 1;
    f->sum = SFX_LOOK;
    f->plan[0].pre = f->plan[1].pre = 1;
    f->hk = 1 - exp(-2 * 3.14159265358979323846 * 250 / rate);
    f->hpk = 1 - exp(-2 * 3.14159265358979323846 * 160 / rate);
    f->inited = 1;
}
/* a new plan (under the mixer's lock) */
static void sfx_set(struct sfx* f, const struct sfx_plan* p)
{
    f->next = *p;
    f->waiting = 1;
}
static int sfx_active(const struct sfx* f) { return f->inited && (f->waiting || f->fading || f->plan[f->cur].on || f->wet_all > 0); }

static void sfx_space_start(struct sfx* f, int space)
{
    static const int prime[SFX_LINES] = {1123, 1327, 1559, 1787, 2053, 2311, 2593, 2903};
    const struct sfx_space* s = &k_sfx_space[space];
    int i;
    if (f->dirty) {
        memset(f->line, 0, sizeof(f->line));
        memset(f->pre, 0, sizeof(f->pre));
        memset(f->diff, 0, sizeof(f->diff));
        memset(f->lp, 0, sizeof(f->lp));
        f->dirty = 0;
    }
    f->space = space;
    if (s->wet <= 0) return;
    for (i = 0; i < SFX_LINES; ++i) {
        f->len[i] = sfx_clip((int)(prime[i] * s->scale * f->rate / 44100) | 1, 16, SFX_LINE - 1);
        f->lg[i] = pow(10.0, -3.0 * f->len[i] / (s->rt * f->rate));
    }
    f->pre_len = sfx_clip((int)(s->pre_ms * f->rate / 1000), 1, SFX_PRE - 1);
    f->dlen[0] = sfx_clip((int)(0.0048 * f->rate), 1, SFX_DIFF - 1);
    f->dlen[1] = sfx_clip((int)(0.0127 * f->rate), 1, SFX_DIFF - 1);
}

static void sfx_eq(const struct sfx_plan* p, double z[SFX_BANDS][4], double* l, double* r)
{
    double x = *l * p->pre, y = *r * p->pre;
    int i;
    for (i = 0; i < p->n; ++i) {
        const double* c = p->c[i];
        double* s = z[i];
        const double a = c[0] * x + s[0], b = c[0] * y + s[2];
        s[0] = c[1] * x - c[3] * a + s[1];
        s[1] = c[2] * x - c[4] * a;
        s[2] = c[1] * y - c[3] * b + s[3];
        s[3] = c[2] * y - c[4] * b;
        x = a;
        y = b;
    }
    *l = x;
    *r = y;
}

/* one frame of music, in units of 16-bit samples; leaves within +-31500 */
static void sfx_run(struct sfx* f, double* pl, double* pr)
{
    const double in_l = *pl, in_r = *pr;
    double l, r;
    int want;
    /* never quite nothing: the filters' last remains would become numbers the processor is very slow with */
    f->noise ^= 1;
    l = in_l + (f->noise ? 1e-9 : -1e-9);
    r = in_r + (f->noise ? 1e-9 : -1e-9);

    if (f->waiting && !f->fading) {
        f->waiting = 0;
        memset(f->z[!f->cur], 0, sizeof(f->z[0]));
        f->plan[!f->cur] = f->next;
        f->fading = 1;
        f->fade = 0;
    }
    if (f->fading) {   /* 40 ms from the old curve to the new one */
        double l2 = l, r2 = r;
        sfx_eq(&f->plan[f->cur], f->z[f->cur], &l, &r);
        sfx_eq(&f->plan[!f->cur], f->z[!f->cur], &l2, &r2);
        f->fade += 1 / (0.04 * f->rate);
        if (f->fade >= 1) { f->fade = 0; f->fading = 0; f->cur = !f->cur; l = l2; r = r2; }
        else { l += (l2 - l) * f->fade; r += (r2 - r) * f->fade; }
    } else sfx_eq(&f->plan[f->cur], f->z[f->cur], &l, &r);

    /* the space: wider sides above 250 Hz, then the reverb. Another room: the old one fades out first */
    want = f->plan[f->fading ? !f->cur : f->cur].space;
    if (want != f->space && f->wet < 1e-4) { f->wet = 0; sfx_space_start(f, want); }
    f->side += (k_sfx_space[want].side - f->side) * (1 / (0.03 * f->rate));
    f->wet += ((want == f->space ? k_sfx_space[want].wet : 0) - f->wet) * (1 / (0.03 * f->rate));
    if (f->side > 1.0005) {
        const double m = (l + r) * 0.5, s = (l - r) * 0.5;
        double h;
        f->hl += (s - f->hl) * f->hk;
        h = s + (s - f->hl) * (f->side - 1);
        l = m + h;
        r = m - h;
    } else f->hl = 0;
    if (f->space && k_sfx_space[f->space].wet > 0 && (f->wet > 1e-4 || want == f->space)) {
        const unsigned at = f->at++;
        const double damp = k_sfx_space[f->space].damp;
        double x = (l + r) * 0.5, out_l = 0, out_r = 0, v[SFX_LINES], sum = 0;
        int i;
        f->hp += (x - f->hp) * f->hpk;   /* no bass into the room */
        x -= f->hp;
        f->pre[at & (SFX_PRE - 1)] = (float)x;
        x = f->pre[(at - (unsigned)f->pre_len) & (SFX_PRE - 1)];
        for (i = 0; i < 2; ++i) {        /* denser from the start */
            const double d = f->diff[i][(at - (unsigned)f->dlen[i]) & (SFX_DIFF - 1)], y = x - 0.6 * d;
            f->diff[i][at & (SFX_DIFF - 1)] = (float)y;
            x = d + 0.6 * y;
        }
        for (i = 0; i < SFX_LINES; ++i) {
            const double d = f->line[i][(at - (unsigned)f->len[i]) & (SFX_LINE - 1)];
            f->lp[i] = d + (f->lp[i] - d) * damp;
            v[i] = f->lp[i] * f->lg[i];
            sum += v[i];
            if (i & 1) out_r += i & 2 ? -d : d; else out_l += i & 2 ? -d : d;
        }
        sum *= 2.0 / SFX_LINES;
        for (i = 0; i < SFX_LINES; ++i) f->line[i][at & (SFX_LINE - 1)] = (float)(v[i] - sum + (i & 4 ? -x : x));
        f->dirty = 1;
        l += out_l * f->wet;
        r += out_r * f->wet;
    }

    {   /* limiter: 128 samples ahead, both sides alike, so a peak is turned down before it comes and nothing is cut off */
        const double al = l < 0 ? -l : l, ar = r < 0 ? -r : r, top = al > ar ? al : ar, need = top > 31500.0 ? 31500.0 / top : 1.0;
        const unsigned t = f->t++, i = t & (SFX_LOOK - 1), cap = SFX_LOOK + 2;
        double low, g, ol, or_;
        while (f->qn && f->qv[(f->qh + f->qn - 1) % cap] >= need) --f->qn;
        f->qv[(f->qh + f->qn) % cap] = need;
        f->qt[(f->qh + f->qn) % cap] = t;
        ++f->qn;
        if (t - f->qt[f->qh] > SFX_LOOK) { f->qh = (f->qh + 1) % cap; --f->qn; }
        low = f->qv[f->qh];
        if (low < f->env) f->env = low; else f->env += (low - f->env) * (1 / (0.08 * f->rate));
        if (f->env > 0.999999) f->env = 1;
        f->sum += f->env - f->box[i];
        f->box[i] = f->env;
        g = f->sum * (1.0 / SFX_LOOK);
        ol = f->dl[i];
        or_ = f->dr[i];
        f->dl[i] = l;
        f->dr[i] = r;
        l = ol * g;
        r = or_ * g;
    }
    /* effect off .. on, 40 ms */
    if (f->plan[f->cur].on || (f->fading && f->plan[!f->cur].on)) { if (f->wet_all < 1) f->wet_all += 1 / (0.04 * f->rate); if (f->wet_all > 1) f->wet_all = 1; }
    else if (!f->fading && f->wet_all > 0) { f->wet_all -= 1 / (0.04 * f->rate); if (f->wet_all < 0) f->wet_all = 0; }
    if (f->wet_all < 1) { l = in_l + (l - in_l) * f->wet_all; r = in_r + (r - in_r) * f->wet_all; }
    *pl = l;
    *pr = r;
}

/* every 50 ms from a thread that is not the audio thread: 1 = *p is a new plan for sfx_set() */
struct sfx_files { char last[120]; int tick, seen; };
static int sfx_poll(struct sfx_files* q, double rate, struct sfx_plan* p, struct sfx_set_* now)
{
    char b[120];
    size_t n = 0;
    FILE* f = fopen(SFX_LIVE, "r");
    if (!f) {
        if (q->seen && --q->tick > 0) return 0;
        q->tick = 20;
        f = fopen(SFX_FILE, "r");
    }
    if (f) { n = fread(b, 1, sizeof(b) - 1, f); fclose(f); }
    b[n] = 0;
    if (q->seen && !strcmp(b, q->last)) return 0;
    if (!q->seen && !n) { q->seen = 1; q->last[0] = 0; return 0; }
    q->seen = 1;
    strcpy(q->last, b);
    sfx_parse(b, now);
    sfx_make_plan(now, rate, p);
    return 1;
}
#endif
