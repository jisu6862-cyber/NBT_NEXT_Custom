// road_test.cpp (PC only) - does RoadLimit tell a camera's limit? usage: road_test roads.bin cameras-evo.bin [PART OUT.txt] (every 5th camera from PART on)
// A virtual car drives the road that leads to each EVO camera (GPS noise 8 m, one position a second); the road's limit is compared
// with the camera's at 400, 200 and 40 m before it.
#include <stdlib.h>
#include <map>
#include "road_limit.hpp"
static double rnd(double a, double b) { return a + (b - a) * (rand() / (double)RAND_MAX); }
struct S { unsigned n, none, right, high, low; };
int main(int argc, char** argv) {
    RoadLimit probe; FILE* f = fopen(argv[2], "rb"); unsigned n = 0; char m[4];
    if (!probe.load(argv[1]) || !f || fread(m, 1, 4, f) != 4 || fread(&n, 4, 1, f) != 1) return 1;
    std::vector<CamDb::Rec> R(n); if (fread(&R[0], 16, n, f) != n) return 1;
    unsigned np = 0; if (fread(&np, 4, 1, f) != 1) return 1;
    std::vector<CamDb::Pt> Q(np); if (fread(&Q[0], 8, np, f) != np) return 1;
    std::map<int, S> T[3]; std::map<int, std::map<int, unsigned> > X; const double at[3] = { 400, 200, 40 };
    unsigned first = 0; const unsigned part = argc > 3 ? atoi(argv[3]) : 0; FILE* o = argc > 4 ? fopen(argv[4], "w") : NULL; int said[3];
    for (unsigned i = 0; i < n; first += R[i++].points) {
        if (i % 5 != part || R[i].points < 1) continue;
        RoadLimit& r = probe; const Fix c(R[i].lat / 1e6, R[i].lon / 1e6); const double k = 111320 * cos(c.lat * 0.0174532925), v = R[i].limit / 3.6;
        double d = 520; int g = 0; static double t = 0; t += 100;                       // a gap: a new drive
        if (Q[first + R[i].points - 1].road < 430) continue;
        for (; d > 20 && g < 3; d -= v, ++t) {
            double be = 0, bn = 0, br = 0, e = 0, no = 0;
            for (unsigned j = 0; j < R[i].points; ++j) {
                const CamDb::Pt& p = Q[first + j];
                if (d <= p.road || j + 1 == R[i].points) { double q = p.road > br ? (d - br) / (p.road - br) : 1; if (q > 1) q = 1; e = be + q * (p.e - be); no = bn + q * (p.n - bn); break; }
                be = p.e; bn = p.n; br = p.road;
            }
            r.fix(Fix(c.lat + (no + rnd(-8, 8)) / 111320, c.lon + (e + rnd(-8, 8)) / k), t);
            if (d <= at[g]) {
                const int l = r.limit(d + rnd(-20, 20)), w = R[i].limit; S& s = T[g][w]; ++s.n;
                if (!l) ++s.none; else if (l == w) ++s.right; else if (l > w) ++s.high; else ++s.low;
                said[g] = l;
                if (g == 2) { ++X[w][l]; if (o) fprintf(o, "%.6f %.6f %d %d %d %d\n", c.lat, c.lon, w, said[0], said[1], l); }
                ++g;
            }
        }
    }
    if (o) fclose(o);
    for (int g = 0; g < 3; ++g) {
        S a = S(); for (std::map<int, S>::iterator i = T[g].begin(); i != T[g].end(); ++i) { a.n += i->second.n; a.none += i->second.none; a.right += i->second.right; a.high += i->second.high; a.low += i->second.low; }
        const double k = (a.n - a.none) / 100.0; printf("%3.0f m before: %u cameras, no limit %.0f%%; right %.0f%%, too high %.0f%%, too low %.0f%%\n", at[g], a.n, 100.0 * a.none / a.n, a.right / k, a.high / k, a.low / k);
    }
    for (std::map<int, std::map<int, unsigned> >::iterator i = X.begin(); i != X.end(); ++i) { printf("camera %3d:", i->first); for (std::map<int, unsigned>::iterator j = i->second.begin(); j != i->second.end(); ++j) printf(" %d:%u", j->first, j->second); printf("\n"); }
    return 0;
}
