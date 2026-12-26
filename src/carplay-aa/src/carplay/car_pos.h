/* car_pos.h - the car's own position, course, height and speed, for the phone (CarPlay: cp_iap2.c, Android Auto:
 * aa_video_capture.cpp; user 2026-12-24: tunnels). Read only, C and C++.
 *
 * Position: the Korean navigation's send ring (/dev/shmem/APN_Shm_MostTelSend, as hud264's NavGps), its messages to 3002,
 * once a second with and without a route (checked with the drive of 2026-12-10), and the map's position (52/00 243 to 2022,
 * three times a second), which is where 202 says the car is 0.85 s later (15 m at 65 km/h, 25 m at 107 km/h):
 *   52/00 243  [2..5] longitude, [6..9] latitude: u32 big-endian, 1/9216000 degree; [10] a heading,
 *              not used: 3 to 4 degrees off the way the car goes, 203 has the right one
 *   CD/01 202  longitude, latitude: u32 big-endian, 1/3600000 degree + 2^31
 *   CD/01 203  [0] heading, 360/256 degree anticlockwise from north; [1..2] height in m + 32768; [5..6] speed in cm/s + 32768
 *   CD/01 C00  [6] satellites used, [7] HDOP * 10
 * Wheel speed: driving.speedActual (km/h) in the plugin's /fs/ram3/nbt-aa-trip; gear: /fs/ram3/nbt-aa-gear.
 *
 * Without GPS (a tunnel): while the navigation's position goes on moving it is passed on. If it stands still or stops coming
 * although the wheels turn, the position is worked out from the last good one with the wheel speed and the heading, until the
 * navigation's moves again (two messages in a row), for at most 15 km or 15 minutes. */
#ifndef NBT_CAR_POS_H
#define NBT_CAR_POS_H

#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CAR_POS_FLAG "/var/opt/hmi/data/rw/NbtAndroidAutoRT/car-gps-on"   /* the switch: no file = as before */

struct car_pos {
    /* the result; valid while ok */
    int ok;            /* there is a position */
    int calc;          /* worked out, not the navigation's */
    double lat, lon;
    double course;     /* degrees clockwise from north, -1 not known */
    double speed;      /* m/s, -1 not known */
    double height;     /* m above the sea */
    int has_height, sats, hdop10;
    double accuracy;   /* m */
    double wheel;      /* the wheel speed in m/s, -1 not known */
    int gear;          /* 1 N, 2 R, 3 P, 5 and up D; -1 not known */
    double calc_m;     /* metres worked out so far */
    double gap;        /* when the navigation's came back: how far off the worked out one was, else -1 */
    /* inside */
    const unsigned char* ring;
    unsigned ring_size;    /* 0 = not open */
    long long tried, scanned, files, step_at, pos_at, head_at, out_at, calc_at;
    long long map_at;
    unsigned seq[4];
    int seen[4], still, moving;
    double nav_lat, nav_lon, nav_speed, est_lat, est_lon;
    long long wheel_good;
};

#define CAR_RING_SIZE 0x82014u
#define CAR_RING_DATA 0x2014u
/* the 2012 software (own F10, NBT_D12505I): 512 entries instead of 1024, and a message has no number in front (16 bytes
 * header, not 20): the newest is the one nearest before the next entry, whose index is the first word */
#define CAR_RING_SIZE_2012 0x81014u
#define CAR_202_LATE 0.85   /* s */

static const char* car_env(const char* name, const char* def)   /* other files for the PC tests */
{
    const char* e = getenv(name);
    return e && *e ? e : def;
}

static unsigned car_le32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static double car_be32(const unsigned char* p) { return p[0] * 16777216.0 + p[1] * 65536.0 + p[2] * 256.0 + p[3]; }

static void car_pos_init(struct car_pos* c)
{
    memset(c, 0, sizeof(*c));
    c->course = c->speed = c->wheel = c->nav_speed = c->gap = -1;
    c->gear = -1;
    c->tried = c->files = c->wheel_good = c->map_at = -1000000;
}

static double car_metres(double la, double lo, double la2, double lo2)
{
    const double n = (la2 - la) * 111320.0, e = (lo2 - lo) * 111320.0 * cos(la * 0.017453292519943295);
    return sqrt(n * n + e * e);
}

/* the wheel speed and the gear, at most five times a second */
static void car_files(struct car_pos* c, long long now)
{
    char b[2048];
    struct stat st;
    int fd;
    if (now - c->files < 200)
        return;
    c->files = now;
    if ((fd = open(car_env("NBT_CAR_TRIP", "/fs/ram3/nbt-aa-trip"), O_RDONLY)) >= 0) {
        const int fresh = fstat(fd, &st) == 0 && time(0) - st.st_mtime <= 10;
        const int n = (int)read(fd, b, sizeof(b) - 1);
        const char* p = 0;
        close(fd);
        if (fresh && n > 0) {
            b[n] = 0;
            p = strstr(b, "\"speedActual\":");
        }
        if (p) {
            const int v = atoi(p + 14);
            if (v >= 0 && v <= 300) {
                c->wheel = v / 3.6;
                c->wheel_good = now;
            }
        }
    }
    if (now - c->wheel_good > 10000 && c->wheel != 0)   /* standing: nothing changes, the file is not written */
        c->wheel = -1;
    if ((fd = open(car_env("NBT_CAR_GEAR", "/fs/ram3/nbt-aa-gear"), O_RDONLY)) >= 0) {
        const int n = (int)read(fd, b, 63);
        int i = 0;
        close(fd);
        b[n > 0 ? n : 0] = 0;
        while (b[i] && (b[i] < '0' || b[i] > '9'))
            ++i;
        c->gear = b[i] ? atoi(b + i) : -1;
    }
}

/* the newest message of each kind in the ring; 1 = position, 2 = heading, 4 = receiver, 8 = the map's position are new since the last look. What is
 * there at the first look may be old: only a later one counts. */
static int car_ring(struct car_pos* c, long long now, unsigned char got[4][16])
{
    static const unsigned char head[4][6] = {{0x02, 0x30, 0xcd, 0x01, 0x02, 0x02}, {0x02, 0x30, 0xcd, 0x01, 0x03, 0x02},   /* to, fblock, inst, fkt */
                                             {0x02, 0x30, 0xcd, 0x01, 0x00, 0x0c}, {0x22, 0x20, 0x52, 0x00, 0x43, 0x02}};
    static const unsigned len[4] = {8, 7, 10, 13};
    unsigned best[4] = {0, 0, 0, 0}, at[4] = {0, 0, 0, 0}, k, i, cap, n, data, hd, next;
    int r = 0;
    if (!c->ring) {
        struct stat st;
        void* p;
        int fd;
        if (now - c->tried < 5000)
            return 0;
        c->tried = now;
        fd = open(car_env("NBT_CAR_RING", "/dev/shmem/APN_Shm_MostTelSend"), O_RDONLY);
        if (fd < 0)
            return 0;
        c->ring_size = fstat(fd, &st) != 0 ? 0 : st.st_size >= (long)CAR_RING_SIZE ? CAR_RING_SIZE : st.st_size == (long)CAR_RING_SIZE_2012 ? CAR_RING_SIZE_2012 : 0;
        p = c->ring_size ? mmap(0, c->ring_size, PROT_READ, MAP_SHARED, fd, 0) : MAP_FAILED;
        close(fd);
        if (p == MAP_FAILED)
            return 0;
        c->ring = (const unsigned char*)p;
    }
    n = c->ring_size == CAR_RING_SIZE_2012 ? 512 : 1024;
    hd = n == 512 ? 16 : 20;
    data = 20 + 8 * n;
    cap = car_le32(c->ring + 12);
    next = car_le32(c->ring) % n;
    if (cap == 0 || cap > c->ring_size - data)
        return 0;
    for (k = 0; k < n; ++k) {
        const unsigned o = car_le32(c->ring + 20 + 8 * k), l = car_le32(c->ring + 24 + 8 * k);
        const unsigned char* t = c->ring + data + o;
        const unsigned order = hd == 20 ? 0 : 1 + (k + n - next) % n;   /* 1 = the oldest entry, n = the newest */
        if (l < hd + 7 || l > 4096 || o >= cap || o + l > cap)
            continue;
        if (t[hd - 6] != 0x0c)
            continue;
        for (i = 0; i < 4; ++i)
            if (!memcmp(t + hd - 12, head[i], 6) && l >= hd + len[i] && (hd == 20 ? car_le32(t + 4) : order) > best[i]) {
                best[i] = hd == 20 ? car_le32(t + 4) : order;
                at[i] = o;
            }
    }
    for (i = 0; i < 4 && hd == 16; ++i)
        if (best[i])
            best[i] = 1 + (best[i] - 1 + next) % n;   /* from here on the entry itself: another one = a new message */
    for (i = 0; i < 4; ++i) {
        unsigned char b[40];
        int first;
        if (!best[i] || best[i] == c->seq[i])
            continue;
        memcpy(b, c->ring + data + at[i], hd + len[i]);
        if ((hd == 20 && car_le32(b + 4) != best[i]) || memcmp(b + hd - 12, head[i], 6))
            continue;   /* overwritten meanwhile: the next look */
        first = !c->seen[i] || (hd == 20 && best[i] < c->seq[i]);
        c->seq[i] = best[i];
        c->seen[i] = 1;
        if (first)
            continue;
        memcpy(got[i], b + hd, len[i]);
        r |= 1 << i;
    }
    return r;
}

/* Call it often (every 200 ms or so) with a millisecond clock that never goes back. 1: a new position for the phone. */
static int car_pos_poll(struct car_pos* c, long long now)
{
    unsigned char got[4][16];
    double v, dt, lat = 0, lon = 0;
    int r;
    if (c->scanned && now - c->scanned < 100)
        return 0;
    c->scanned = now;
    car_files(c, now);
    r = car_ring(c, now, got);
    if (r & 2) {
        const double s = (((got[1][5] << 8) | got[1][6]) - 32768) / 100.0;
        const double h = ((got[1][1] << 8) | got[1][2]) - 32768;
        if (got[1][0] != 255)
            c->course = ((256 - got[1][0]) % 256) * 360.0 / 256;
        c->nav_speed = s >= 0 && s < 100 ? s : -1;
        c->has_height = h > -500 && h < 9000;
        c->height = h;
        c->head_at = now;
    }
    if (r & 4) {
        c->sats = got[2][6] <= 14 ? got[2][6] : 0;
        c->hdop10 = got[2][7] >= 1 && got[2][7] <= 80 ? got[2][7] : 0;
    }
    if (now - c->head_at > 3000)
        c->nav_speed = -1;
    v = c->wheel >= 0 ? c->wheel : c->nav_speed;
    c->speed = c->nav_speed >= 0 && (c->wheel < 0 || fabs(c->nav_speed - c->wheel) < 1.5) ? c->nav_speed : v;
    /* where the car is by the wheels: from the last position on */
    dt = c->step_at ? (now - c->step_at) / 1000.0 : 0;
    c->step_at = now;
    if (dt > 5)
        dt = 5;
    if (c->pos_at && v > 0 && c->course >= 0) {
        const double a = (c->course + (c->gear == 2 ? 180 : 0)) * 0.017453292519943295, m = c->speed > 0 ? c->speed * dt : v * dt;
        c->est_lat += m * cos(a) / 111320.0;
        c->est_lon += m * sin(a) / (111320.0 * cos(c->est_lat * 0.017453292519943295));
        if (c->calc)
            c->calc_m += m;
    }
    if (r & 8) {   /* the map's position: the freshest */
        lon = car_be32(got[3] + 2) / 9216000.0;
        lat = car_be32(got[3] + 6) / 9216000.0;
        c->map_at = now;
    } else if ((r & 1) && now - c->map_at > 1500) {   /* only the older one: brought forward by its delay */
        lon = (car_be32(got[0]) - 2147483648.0) / 3600000.0;
        lat = (car_be32(got[0] + 4) - 2147483648.0) / 3600000.0;
        if (v > 0 && c->course >= 0) {
            const double a = (c->course + (c->gear == 2 ? 180 : 0)) * 0.017453292519943295;
            lat += v * CAR_202_LATE * cos(a) / 111320.0;
            lon += v * CAR_202_LATE * sin(a) / (111320.0 * cos(lat * 0.017453292519943295));
        }
    }
    if (lat > 32 && lat < 39.5 && lon > 124 && lon < 132.5 && (!c->pos_at || now - c->pos_at >= 900)) {   /* once a second */
        const double t = c->pos_at ? (now - c->pos_at) / 1000.0 : 0;
        const double m = c->pos_at ? car_metres(c->nav_lat, c->nav_lon, lat, lon) : 0;
        const int stuck = c->pos_at && v > 3 && m < 0.25 * v * t;
        const int moved = m > 2 && m >= 0.5 * v * t;   /* at walking pace neither: stay with what counts now */
        c->still = stuck ? c->still + 1 : moved ? 0 : c->still;
        c->moving = moved ? c->moving + 1 : 0;
        c->nav_lat = lat;
        c->nav_lon = lon;
        c->pos_at = now;
        if (c->calc && c->moving >= 2) {   /* the navigation's is back */
            c->gap = car_metres(c->est_lat, c->est_lon, lat, lon);
            c->calc = 0;
        }
        if (!c->calc && stuck && c->ok) {   /* the first that stands still: by the wheels already */
            c->lat = c->est_lat;
            c->lon = c->est_lon;
            c->out_at = now;
            return 1;
        }
        if (!c->calc && !stuck) {
            c->ok = 1;
            c->est_lat = c->lat = lat;
            c->est_lon = c->lon = lon;
            c->accuracy = c->hdop10 ? c->hdop10 / 2.0 : 10;
            if (c->accuracy < 5)
                c->accuracy = 5;
            c->out_at = now;
            return 1;
        }
    }
    if (!c->calc && c->ok && v > 1 && c->course >= 0 && (c->still >= 2 || now - c->pos_at > 1400)) {
        c->calc = 1;
        c->calc_m = car_metres(c->lat, c->lon, c->est_lat, c->est_lon);
        c->calc_at = now;
        c->moving = 0;
        c->gap = -1;
        c->out_at = 0;
    }
    if (c->calc && c->ok) {
        if (c->calc_m > 15000 || now - c->calc_at > 900000) {
            c->ok = 0;
            c->calc = 0;
            return 0;
        }
        if (now - c->out_at >= 950) {
            c->lat = c->est_lat;
            c->lon = c->est_lon;
            c->accuracy = 10 + c->calc_m * 0.03;
            c->out_at = now;
            return 1;
        }
    } else if (c->ok && now - c->pos_at > 15000)   /* nothing more from the navigation, and the car stands */
        c->ok = 0;
    return 0;
}

/* ---- NMEA sentences for the iPhone, without line end; the length ---- */

static int car_nmea_end(char* s, int n)
{
    unsigned x = 0;
    int i;
    for (i = 1; i < n; ++i)
        x ^= (unsigned char)s[i];
    return n + sprintf(s + n, "*%02X", x);
}

static void car_ddmm(char* out, double deg, int lat)
{
    const double a = fabs(deg);
    long m = (long)(a * 600000.0 + 0.5);   /* 1/10000 minute, so 59.99996 does not become 60 */
    sprintf(out, lat ? "%02ld%02ld.%04ld,%c" : "%03ld%02ld.%04ld,%c", m / 600000, m / 10000 % 60, m % 10000,
            lat ? (deg < 0 ? 'S' : 'N') : (deg < 0 ? 'W' : 'E'));
}

static int car_gga(char* s, const struct car_pos* c, time_t utc)   /* s: 128 bytes */
{
    char la[24], lo[24];
    struct tm t;
    gmtime_r(&utc, &t);
    car_ddmm(la, c->lat, 1);
    car_ddmm(lo, c->lon, 0);
    return car_nmea_end(s, sprintf(s, "$GPGGA,%02d%02d%02d.00,%s,%s,1,%02d,%.1f,%.1f,M,0.0,M,,", t.tm_hour, t.tm_min, t.tm_sec, la, lo,
                                   c->sats ? c->sats : 4, c->accuracy / 5 > 50 ? 50.0 : c->accuracy / 5, c->has_height ? c->height : 0.0));
}

static int car_rmc(char* s, const struct car_pos* c, time_t utc)
{
    char la[24], lo[24];
    struct tm t;
    gmtime_r(&utc, &t);
    car_ddmm(la, c->lat, 1);
    car_ddmm(lo, c->lon, 0);
    return car_nmea_end(s, sprintf(s, "$GPRMC,%02d%02d%02d.00,A,%s,%s,%.2f,%.2f,%02d%02d%02d,,", t.tm_hour, t.tm_min, t.tm_sec, la, lo,
                                   c->speed > 0 ? c->speed * 1.94384449 : 0.0, c->course >= 0 ? c->course : 0.0,
                                   t.tm_mday, t.tm_mon + 1, t.tm_year % 100));
}

/* the wheel speed (PASCD), n = 1..10 samples: time in ms, mm/s, gear as in car_pos (R once = R for all) */
struct car_sample { long long ms; long mms; int gear; };
static int car_pascd(char* s, const struct car_sample* v, int n)   /* s: 256 bytes */
{
    const long long t = v[0].ms % 86400000;
    char g = v[n - 1].gear == 1 ? 'N' : v[n - 1].gear == 3 ? 'P' : v[n - 1].gear >= 5 ? 'D' : 'U';
    int i, k;
    for (i = 0; i < n; ++i)
        if (v[i].gear == 2)
            g = 'R';
    k = sprintf(s, "$PASCD,%ld.%03ld,C,%c,0,%d", (long)(t / 1000), (long)(t % 1000), g, n);
    for (i = 0; i < n; ++i) {
        const long o = (long)((v[i].ms - v[0].ms + 5) / 10);
        k += sprintf(s + k, ",%ld.%02ld,%ld.%03ld", o / 100, o % 100, v[i].mms / 1000, v[i].mms % 1000);
    }
    return car_nmea_end(s, k);
}

#endif