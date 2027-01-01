// scene_dump.cpp (PC only) - what hud264 sends to the HUD for a few moments of a drive: the real driver (Core, Hud6waDisplay) on a
// stand-in HUD of the car's size (126 x 77). One line per call:
//   SCENE name | POLY handle colour type x,y ... | TEXT handle utf16-hex | SHOW handle on | SWITCH hide show | CLEAR handle | # log
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <map>
#include "cluster/nav_core.hpp"
#include "cluster/hud_menu.hpp"

using namespace nbt;
using namespace nbt::hudterm;
using namespace nbt::kombinav;

namespace nbt { namespace kombinav { volatile int g_hud264SpeedKmh = 60; volatile int g_hud264LimitKmh = 0; volatile int g_hud264Avg = -1; volatile int g_hud264EndNow = 0; } }

struct DumpPort : public Port {
    std::map<int, int> fill;
    SubmitResult submit(const Batch& b) {
        for (size_t i = 0; i < b.calls.size(); ++i) {
            const Call& c = b.calls[i];
            const std::vector<uint8_t>& p = c.payload;
            const int h = p.size() > 1 ? rdBe16(&p[0]) : 0;
            if (c.fkt == kSetFillColor) {
                fill[h] = p[2];
            } else if (c.fkt == kRemoveAllItems) {
                printf("CLEAR %d\n", h);
            } else if (c.fkt == kSetVisibility) {
                printf("SHOW %d %d\n", h, p[2]);
            } else if (c.fkt == kSwitchVisibility) {
                printf("SWITCH %d %d\n", h, rdBe16(&p[2]));
            } else if (c.fkt == kAddPolygon) {
                printf("POLY %d %d %d", h, fill[h], p[4]);
                for (int k = 0; k < p[5]; ++k)
                    printf(" %d,%d", (int16_t)rdBe16(&p[6 + 4 * k]), (int16_t)rdBe16(&p[8 + 4 * k]));
                printf("\n");
            } else if (c.fkt == kTextareaSetText) {
                printf("TEXT %d ", h);
                for (size_t k = 3; k < p.size(); ++k) printf("%02x", p[k]);
                printf("\n");
            } else {
                printf("OTHER %03X %d\n", c.fkt, h);
            }
        }
        return kQueued;
    }
    Status status() const { return kReady; }
    uint32_t epoch() const { return 0; }
    bool waiting(int) const { return false; }
    void reset() {}
    bool waitIdle(uint32_t) { return true; }
    bool measuredSize(int& w, int& h) const { w = 126; h = 77; return true; }
    bool measuring() const { return false; }
    bool claim() { return true; }
    uint32_t textRefusals(uint16_t* h) const { if (h) *h = 0; return 0; }
};

static void logFn(const char* l, void*) { printf("# %s\n", l); }

struct Scene { const char* name; int type, limit; const char* road; const char* dist; long long m; int avg, unit; };

int main() {
    if (getenv("MENU")) { hudMenu().outline = atoi(getenv("MENU")); hudMenu().colour = atoi(strchr(getenv("MENU"), ',') + 1); }
    const Scene menu[] = {
        { "far", 8, 0, "테헤란로", "850", 850, -1, 1 },
        { "near", 8, 0, "테헤란로", "60", 60, -1, 1 },
        { "uturn", 10, 0, "테헤란로", "60", 60, -1, 1 },
        { "round", 32, 0, "테헤란로", "60", 60, -1, 1 },
        { "slight", 6, 0, "테헤란로", "60", 60, -1, 1 },
        { "camera", 36, 60, "신호과속", "300", 300, -1, 1 },
    };
    const Scene all[] = {
        { "guide", 8, 0, "테헤란로", "850", 850, -1, 1 },
        { "cam60", 36, 60, "신호과속", "490", 490, -1, 1 },
        { "cam100", 36, 100, "과속단속", "950", 950, -1, 1 },
        { "cam50", 36, 50, "이동식단속", "300", 300, -1, 1 },
        { "section", 36, 110, "구간단속 시작", "820", 820, -1, 1 },
        { "sec1", 36, 110, "구간단속", "5.7", 5700, 104, 3 },
        { "sec2", 36, 110, "구간단속", "480", 480, 97, 1 },
        { "sec3", 36, 80, "구간단속", "2.3", 2300, 78, 3 },
        { "phone", 36, 60, "박스형", "420", 420, -1, 1 },
        { "back", 8, 0, "테헤란로", "330", 330, -1, 1 },
    };
    const Scene* s = getenv("MENU") ? menu : all;
    const size_t count = getenv("MENU") ? sizeof(menu) / sizeof(menu[0]) : sizeof(all) / sizeof(all[0]);
    DumpPort port;
    Hud6waDisplay d(port, k6wa, false);
    kombinav::Core core(d, Settings(), &logFn, NULL);
    unsigned seq = 0;
    double t = 10;
    for (size_t i = 0; i < count; ++i) {
        printf("SCENE %s\n", s[i].name);
        g_hud264LimitKmh = s[i].limit;
        g_hud264Avg = s[i].avg;
        for (int k = 0; k < 12; ++k, t += 0.5) {
            if (s[i].avg > 0) g_hud264Avg = k < 6 ? 0 : k < 9 ? s[i].avg + 2 : s[i].avg;   // none yet, then changing
            NavView v;
            v.aa_type = s[i].type;
            v.road = s[i].road;
            v.dist_text = s[i].dist;
            v.aa_unit = s[i].unit;
            v.has_step_m = true;
            v.step_m = s[i].m;
            v.pos_seq = ++seq;
            v.step_pos_seq = seq - 1;
            v.step_seq = (unsigned)i + 1;
            core.step(&v, t, "", false);
        }
    }
    for (int now = 0; now < 2; ++now) {                     // the end: a guidance (cleared after 8 s), a camera (at once)
        NavView v;
        v.aa_type = 36; v.road = "신호과속"; v.dist_text = "30"; v.aa_unit = 1; v.has_step_m = true; v.step_m = 30;
        v.pos_seq = ++seq; v.step_pos_seq = seq - 1; v.step_seq = 100 + now;
        g_hud264LimitKmh = 50; g_hud264Avg = -1; g_hud264EndNow = 0;
        for (int k = 0; k < 6; ++k, t += 0.5) core.step(&v, t, "", false);
        g_hud264EndNow = now;
        const double t0 = t;
        for (; core.shown() && t < t0 + 20; t += 0.1) core.step(NULL, t, "guidance ended", true);
        printf("END %s: cleared after %.1f s\n", now ? "camera" : "guidance", t - t0);
    }
    return 0;
}
