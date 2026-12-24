// sec_sim.cpp (PC only) - virtual drives through speed-check sections: SecRun against the true average.
// usage: sec_sim CAMS.bin SECTIONS.bin N:FILE.line...   N = the section the road goes through, or x:FILE = just drive it, both ways
// The speed swings between 60 and 110 % of the section's limit, with one stop of 40 s; positions once a second, 8 m of noise.
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include "section.hpp"
static double rnd(double a, double b) { return a + (b - a) * (rand() / (double)RAND_MAX); }
int main(int argc, char** argv) {
    CamDb cams; SecDb secs;
    if (argc < 4 || !cams.load(argv[1]) || !secs.load(argv[2], cams)) { printf("files not read\n"); return 1; }
    unsigned noStart = 0, noEnd = 0;
    for (size_t i = 0; i < secs.size(); ++i) { noStart += secs.startCam(i) < 0; noEnd += secs.endCam(i) < 0; }
    printf("%u sections, start not in the camera list %u, end %u\n", (unsigned)secs.size(), noStart, noEnd);
    srand(5);
    unsigned drives = 0, started = 0, ended = 0, off1 = 0, off2 = 0; double worst = 0, leftWorst = 0;
    for (int a = 3; a < argc; ++a) for (int back = 0; back < (argv[a][0] == 'x' ? 2 : 1); ++back) {
        const int sec = argv[a][0] == 'x' ? -1 : atoi(argv[a]);
        std::vector<Fix> L; FILE* f = fopen(strchr(argv[a], ':') + 1, "r"); double x, y;
        while (f && fscanf(f, "%lf %lf", &x, &y) == 2) L.push_back(Fix(x, y));
        if (f) fclose(f);
        if (back) std::reverse(L.begin(), L.end());
        std::vector<double> at(1, 0);
        for (size_t i = 1; i < L.size(); ++i) { double e, n; offsetM(L[i - 1], L[i], e, n); at.push_back(at.back() + sqrt(e * e + n * n)); }
        double s0 = 0, s1 = at.back();
        if (sec >= 0) {                                               // where the road passes the two cameras
            double b0 = 1e9, b1 = 1e9;
            for (size_t i = 1; i < L.size(); ++i) for (int k = 0; k <= 20; ++k) {
                const double q = k / 20.0; const Fix p(L[i-1].lat + q * (L[i].lat - L[i-1].lat), L[i-1].lon + q * (L[i].lon - L[i-1].lon)); double e, n;
                offsetM(p, Fix(secs.at(sec).lat0 / 1e6, secs.at(sec).lon0 / 1e6), e, n); if (e * e + n * n < b0 - 1) { b0 = e * e + n * n; s0 = at[i-1] + q * (at[i] - at[i-1]); }
                offsetM(p, Fix(secs.at(sec).lat1 / 1e6, secs.at(sec).lon1 / 1e6), e, n); if (e * e + n * n < b1 - 1) { b1 = e * e + n * n; s1 = at[i-1] + q * (at[i] - at[i-1]); }
            }
        }
        CamRank rank(cams); SecRun run(secs, cams, rank);
        const double lim = sec >= 0 ? secs.at(sec).limit : 80; double s = 0, t0 = 0; bool was = false, stopped = false, gone = false; size_t i = 1; double lastAvg = 0, endErr = -1, waitS = 0;
        ++drives;
        for (double t = 0; s < at.back(); ++t) {
            double v = lim / 3.6 * (0.85 + 0.25 * sin(t / 25));
            if (sec >= 0 && !stopped && s > (s0 + s1) / 2) { v = 0; if (++waitS >= 40) stopped = true; }
            const double p0 = s; s += v;
            if (p0 < s0 && s >= s0) t0 = t + (s0 - p0) / v;
            while (i + 1 < L.size() && at[i] < s) ++i;
            const double q = at[i] > at[i-1] ? (s - at[i-1]) / (at[i] - at[i-1]) : 0;
            Fix p(L[i-1].lat + q * (L[i].lat - L[i-1].lat) + rnd(-8, 8) / 111320, L[i-1].lon + q * (L[i].lon - L[i-1].lon) + rnd(-8, 8) / 89000);
            const double T = t + 1;
            const double shown = getenv("NOSPEED") ? -1 : v * 3.6 * 1.015;           // the car's speed reads 1.5 % high, or is missing
            rank.fix(p, T); rank.decide((int)(v * 3.6)); run.fix(p, T, shown);
            if (run.active() && !was) { was = true; if (sec >= 0) ++started; else printf("   started on %s%s at %.1f km\n", strchr(argv[a], ':') + 1, back ? " back" : "", s / 1000); }
            if (run.active() && sec >= 0 && s > s0 + 300) {
                lastAvg = run.averageKmh(T, v * 3.6); const double truth = (s - s0) / (T - t0) * 3.6; endErr = fabs(lastAvg - truth);
                const double le = fabs(run.leftM(T, v * 3.6) - (s1 - s)); if (le > leftWorst) leftWorst = le;
            }
            if (was && !run.active()) { was = false; if (sec >= 0 && !gone) { gone = true; if (fabs(s - s1) < 120) ++ended; else printf("   section %d over at %.0f m, end camera at %.0f\n", sec, s, s1); } }
        }
        if (sec >= 0) {
            if (endErr < 0) printf("   section %d never started: %.6f %.6f\n", sec, secs.at(sec).lat0 / 1e6, secs.at(sec).lon0 / 1e6);
            else { if (endErr > worst) worst = endErr; off1 += endErr > 1; off2 += endErr > 2; }
        }
    }
    printf("drives %u, sections started %u, ended at the end camera %u; average at the end: worst %.1f km/h off, more than 1 off %u, more than 2 off %u; metres left: worst %.0f m off\n", drives, started, ended, worst, off1, off2, leftWorst);
    return 0;
}
