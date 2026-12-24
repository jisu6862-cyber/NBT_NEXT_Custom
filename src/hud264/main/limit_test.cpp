// limit_test.cpp (PC only) - CamLimit on the real list with made-up approaches, and NavGps on recorded telegrams
// usage: limit_test cameras.bin [shm recording]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "cam_limit.hpp"

static double rnd(double a, double b) { return a + (b - a) * (rand() / (double)RAND_MAX); }

// drives to the place over a bent road; returns the limit at the end, *firstM = the distance where one was first shown, *changed
static int approach(const CamDb& db, const Fix& cam, double& firstM, bool& changed, double kmh) {
    CamLimit cl(db);
    const double v = kmh / 3.6, start = rnd(300, 1000), bend = rnd(-0.5, 0.5) / 1000;     // radians per metre
    double h = rnd(0, 6.2831853), e = 0, n = 0;                        // backwards from the camera
    std::vector<Fix> road;                                             // every metre
    for (int m = 0; m <= 1300; ++m) {
        road.push_back(Fix(cam.lat + n / 111320.0, cam.lon + e / (111320.0 * cos(cam.lat * 0.0174533))));
        e += sin(h); n += cos(h); h += bend;
    }
    int shown = 0;
    firstM = -1; changed = false;
    const double lag = rnd(0, 1), off = rnd(-25, 25);                  // the position's age, the phone's distance error
    for (double t = 0, d = 1200; d > 5; ++t, d -= v) {
        const int at = (int)(d + lag * v);
        if (at > 1300) continue;
        Fix p = road[at];
        p.lat += rnd(-8, 8) / 111320.0; p.lon += rnd(-8, 8) / 90000.0;
        cl.fix(p, t);
        if (d <= start) {
            cl.camera(d + off, v);
            const int l = cl.limit();
            if (l && firstM < 0) firstM = d;
            if (shown && l && l != shown) changed = true;
            if (l) shown = l;
        }
    }
    return cl.limit();
}

// CamRank (GPS, with or without the phone): a bent road through camera k, from 1300 m before it to 300 m past it.
struct RankRun { double firstM, endM; bool other, ever; };
static unsigned g_twin = 0;   // positions where a camera within 60 m of the target, with another limit, was announced
static RankRun rankApproach(const CamDb& db, size_t k, double kmh) {
    CamRank r(db);
    const Fix cam = db.pos(k);
    const double v = kmh / 3.6, bend = rnd(-0.5, 0.5) / 1000;
    const double c = 111320.0 * cos(cam.lat * 0.0174533);
    std::vector<Fix> before, after;                                    // every metre, from the camera outwards
    double h = rnd(0, 6.2831853), e = 0, n = 0, hb = h;
    for (int m = 0; m <= 1300; ++m) { before.push_back(Fix(cam.lat + n / 111320.0, cam.lon + e / c)); e += sin(h); n += cos(h); h += bend; }
    e = n = 0; h = hb + 3.14159265;
    for (int m = 0; m <= 300; ++m) { after.push_back(Fix(cam.lat + n / 111320.0, cam.lon + e / c)); e += sin(h); n += cos(h); h -= bend; }
    RankRun out = { -1, 0, false, false };
    bool on = false;
    for (double t = 0, d = 1300; d > -300; ++t, d -= v) {
        Fix p = d >= 0 ? before[(int)d] : after[(int)-d];
        p.lat += rnd(-8, 8) / 111320.0; p.lon += rnd(-8, 8) / 90000.0;
        r.fix(p, t);
        r.decide((int)kmh);
        size_t idx; double m;
        bool a = r.announced(idx, m);
        if (a && idx != k && db.at(idx).limit == db.at(k).limit) {         // the same limit at the same place: shown alike
            double e, n;
            offsetM(cam, db.pos(idx), e, n);
            if (e * e + n * n <= 60 * 60) idx = k;
        }
        if (a && idx == k) { if (out.firstM < 0) out.firstM = d; out.ever = true; on = true; }
        else if (a && d > 0 && out.firstM < 0 && db.at(idx).limit != db.at(k).limit) {
            double e, n;
            offsetM(cam, db.pos(idx), e, n);
            if (e * e + n * n > 60 * 60) out.other = true; else g_twin++;   // a twin: the same place, the other direction
        }
        if (on && !(a && idx == k)) { out.endM = d; on = false; }
    }
    return out;
}

// 2026-12-12 road test: the car comes to `at` m of camera k on a straight road, then (turn) leaves it at 90 degrees, or
// (turn = false) stops there for 60 s and goes on past the camera. Returns the seconds the camera stayed announced after
// the turn (-1: never announced; 999: still on at the end); for a stop, *kept = still announced at the end of the stop.
static unsigned g_atStop = 0, g_letGo = 0;
static double rankLeave(const CamDb& db, size_t k, double kmh, double at, bool turn, bool& kept, double& endM) {
    CamRank r(db);
    const Fix cam = db.pos(k);
    const double v = kmh / 3.6, c = 111320.0 * cos(cam.lat * 0.0174533), h = rnd(0, 6.2831853);
    const double ue = sin(h), un = cos(h), side = rnd(-12, 12);        // the road's direction, the camera beside it
    double t = 0, gone = -1, onAt = -1;
    bool seen = false;
    kept = false; endM = 0;
    Fix p;
    size_t idx; double m;
    for (double d = 900; d > at; d -= v, ++t) {                       // in
        p = Fix(cam.lat + (-un * d + ue * side) / 111320.0, cam.lon + (-ue * d - un * side) / c);
        p.lat += rnd(-8, 8) / 111320.0; p.lon += rnd(-8, 8) / 90000.0;
        r.fix(p, t); r.decide((int)kmh);
        if (r.announced(idx, m) && idx == k) seen = true;
    }
    if (!seen) return -1;
    if (turn) {
        const double e0 = -ue * at + un * side, n0 = -un * at - ue * side;   // turn right, drive 600 m
        for (double s = 0; s < 600; s += v, ++t) {
            Fix q(cam.lat + (n0 - ue * s) / 111320.0, cam.lon + (e0 + un * s) / c);
            q.lat += rnd(-8, 8) / 111320.0; q.lon += rnd(-8, 8) / 90000.0;
            r.fix(q, t); r.decide((int)kmh);
            const bool a = r.announced(idx, m) && idx == k;
            if (!a && gone < 0) gone = s / v;
            if (a && gone >= 0) onAt = s;                               // came back on
        }
        if (onAt >= 0) return 999;
        return gone < 0 ? 999 : gone;
    }
    g_atStop += r.announced(idx, m) && idx == k;
    for (int s = 0; s < 60; ++s, ++t) {                               // stopped at a light: GPS noise only
        Fix q = p; q.lat += rnd(-6, 6) / 111320.0; q.lon += rnd(-6, 6) / 90000.0;
        r.fix(q, t); r.decide(0);
    }
    kept = r.announced(idx, m) && idx == k;
    g_letGo += r.letGo();
    bool on = kept;
    for (double d = at; d > -300; d -= v, ++t) {                       // on, past the camera
        Fix q(cam.lat + (-un * d + ue * side) / 111320.0, cam.lon + (-ue * d - un * side) / c);
        q.lat += rnd(-8, 8) / 111320.0; q.lon += rnd(-8, 8) / 90000.0;
        r.fix(q, t); r.decide((int)kmh);
        const bool a = r.announced(idx, m) && idx == k;
        if (on && !a) { endM = d; on = false; }
    }
    return 0;
}

int main(int argc, char** argv) {
    CamDb db;
    if (argc < 2 || !db.load(argv[1])) { printf("no list\n"); return 1; }
    srand(1);
    unsigned ok = 0, none = 0, wrong = 0, chg = 0, total = 4000;
    double sum = 0;
    for (unsigned i = 0; i < total; ++i) {
        const size_t k = rand() % db.size();
        double f; bool c;
        const int l = approach(db, db.pos(k), f, c, db.at(k).limit * rnd(0.6, 1.2));
        if (!l) ++none; else if (l == (int)db.at(k).limit) { ++ok; sum += f; } else ++wrong;
        chg += c;
    }
    printf("listed cameras: %u, right %u, none %u, wrong %u, changed on the way %u, first shown at %.0f m on average\n", total, ok,
           none, wrong, chg, ok ? sum / ok : 0);
    // a camera that is not in the list, 150-400 m beside a listed one (dense places: the worst case) and anywhere on motorways
    unsigned shown = 0;
    for (unsigned i = 0; i < total; ++i) {
        const Fix a = db.pos(rand() % db.size());
        const double r = rnd(150, 400), w = rnd(0, 6.2831853);
        double f; bool c;
        if (approach(db, Fix(a.lat + r * cos(w) / 111320.0, a.lon + r * sin(w) / 90000.0), f, c, rnd(30, 130))) ++shown;
    }
    printf("unlisted cameras beside a listed one: %u, a limit shown for %u\n", total, shown);
    // 2026-12-11: a motorway at 100-130 km/h past a listed 30-50 camera: must stay empty
    unsigned low = 0, lowShown = 0;
    for (unsigned i = 0; i < total; ++i) {
        const size_t k = rand() % db.size();
        if (db.at(k).limit > 50) continue;
        ++low;
        double f; bool c;
        if (approach(db, db.pos(k), f, c, rnd(100, 130))) ++lowShown;
    }
    printf("motorway speed past 30-50 cameras: %u, a limit shown for %u\n", low, lowShown);
    // 2026-12-11: CamRank, GPS with or without the phone
    for (int fast = 0; fast < 2; ++fast) {
        unsigned runs = 0, shown = 0, other = 0, low = 0, lowShown = 0, lateEnd = 0;
        double first = 0, firstMax = 0, firstMin = 1e9, endMax = -1e9;
        for (unsigned i = 0; i < total; ++i) {
            const size_t k = rand() % db.size();
            const double kmh = fast ? rnd(80, 120) : rnd(20, 79);
            const RankRun r = rankApproach(db, k, kmh);
            const bool excluded = fast && (db.at(k).limit == 30 || db.at(k).limit == 50);
            if (excluded) { ++low; lowShown += r.ever; continue; }
            ++runs;
            if (r.ever) {
                ++shown; first += r.firstM;
                if (r.firstM > firstMax) firstMax = r.firstM;
                if (r.firstM < firstMin) firstMin = r.firstM;
                if (r.endM < endMax || endMax < -1e8) endMax = r.endM > endMax ? r.endM : endMax;
                if (r.endM < -60) ++lateEnd;
            }
            other += r.other;
        }
        printf("rank %s: %u cameras, announced %u (first at %.0f m on average, %.0f..%.0f), another limit first %u, "
               "ended later than 60 m past %u", fast ? "80-120 km/h" : "20-79 km/h", runs, shown, shown ? first / shown : 0,
               firstMin, firstMax, other, lateEnd);
        if (fast) printf("; 30/50 cameras %u, announced %u", low, lowShown);
        printf(" (twin positions %u)\n", g_twin);
        g_twin = 0;
    }
    // 2026-12-12: leaving the camera's road (turned off at 150-400 m), and a stop at a light at 100-300 m
    {
        unsigned runs = 0, stuck = 0, back = 0, stops = 0, keptN = 0, late = 0;
        double sum = 0, worst = 0;
        for (unsigned i = 0; i < total; ++i) {
            const size_t k = rand() % db.size();
            bool kept; double endM;
            const double kmh = rnd(15, 60);
            if (db.at(k).limit < 60 && kmh > 79) continue;
            const double g = rankLeave(db, k, kmh, rnd(150, 400), true, kept, endM);
            if (g < 0) continue;
            ++runs;
            if (g >= 999) ++stuck; else { sum += g; if (g > worst) worst = g; }
        }
        for (unsigned i = 0; i < total; ++i) {
            const size_t k = rand() % db.size();
            bool kept; double endM;
            if (rankLeave(db, k, rnd(15, 60), rnd(100, 300), false, kept, endM) < 0) continue;
            ++stops; keptN += kept;
            if (endM < -60) ++late;
        }
        printf("turned off the camera's road: %u, let go after %.1f s on average (worst %.0f s), still on / back on %u (%u)\n",
               runs, runs > stuck ? sum / (runs - stuck) : 0, worst, stuck, back);
        printf("stopped 60 s at a light before it: %u, announced as it stopped %u, let go %u, still announced after the stop %u, ended later than 60 m past %u\n",
               stops, g_atStop, g_letGo, keptN, late);
    }

    if (argc > 2) {                                                   // the recorded ring, telegram by telegram
        static unsigned char m[0x82014];
        const unsigned cap = 0x80000;
        memcpy(m + 12, &cap, 4);
        FILE* f = fopen(argv[2], "r");
        char line[16384];
        unsigned seq = 0, slot = 0, pos = 0, fixes = 0, jumps = 0;
        bool seen = false;
        Fix last, p;
        while (f && fgets(line, sizeof(line), f)) {
            const char* h = strstr(line, " : ");
            if (line[0] == '#' || !h) continue;
            unsigned char t[4096];
            unsigned l = 0;
            for (h += 2; l < sizeof(t) && h[0] == ' ' && h[1] > ' '; h += 3) t[l++] = (unsigned char)strtoul(std::string(h + 1, 2).c_str(), NULL, 16);
            if (l < 20) continue;
            if (pos + l > cap) pos = 0;
            memcpy(m + 0x2014 + pos, t, l);
            memcpy(m + 20 + 8 * slot, &pos, 4);
            memcpy(m + 24 + 8 * slot, &l, 4);
            slot = (slot + 1) % 1024;
            pos += l;
            if (!NavGps::newest(m, seq, seen, p)) continue;
            double e = 0, n = 0;
            if (fixes) offsetM(last, p, e, n);
            if (e * e + n * n > 100 * 100) ++jumps;
            last = p;
            ++fixes;
        }
        printf("recorded ring: %u positions, jumps over 100 m: %u\n", fixes, jumps);
    }
    return 0;
}
