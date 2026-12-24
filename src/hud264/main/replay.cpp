// replay.cpp (PC only) - a recorded drive (hud-text's navlog) through CamTrack, NBT-AAD's Core and the 6WA driver on a
// fake HUD of the car's size (126x77). usage: replay NAVLOG [FROM TO]   (HH:MM:SS: print only these)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <string>
#include <vector>
#include "cluster/nav_core.hpp"
#include "cam_track.hpp"

using namespace nbt;
using namespace nbt::hudterm;
using namespace nbt::kombinav;

struct FakePort : public Port {
    unsigned batches, calls;
    FakePort() : batches(0), calls(0) {}
    SubmitResult submit(const Batch& b) {
        for (size_t i = 0; i < b.calls.size(); ++i) assert(callOk(b.calls[i], handlesOf(k6wa)));
        assert(b.calls.size() <= batchCap(k6wa, false));
        ++batches;
        calls += (unsigned)b.calls.size();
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

#ifdef HUD264
namespace nbt { namespace kombinav { volatile int g_hud264SpeedKmh = -1; volatile int g_hud264LimitKmh = 0; } }
#endif

static bool g_print = true;
static void logFn(const char* l, void*) { if (g_print) printf("      HUD %s\n", l); }

static std::string field(const std::string& s, const char* key, const char* end) {
    size_t i = s.find(key);
    if (i == std::string::npos) return "";
    i += strlen(key);
    size_t j = s.find(end, i);
    return s.substr(i, j == std::string::npos ? std::string::npos : j - i);
}

int main(int argc, char** argv) {
    FILE* f = fopen(argv[1], "r");
    if (!f) return 1;
    const std::string from = argc > 3 ? argv[2] : "", to = argc > 3 ? argv[3] : "99";
    const bool track = !getenv("NO_TRACK");
    FakePort port;
    Hud6waDisplay d(port, k6wa, false);
    kombinav::Core core(d, Settings(), &logFn, NULL);
    CamTrack cam;
    const int kmh = getenv("KMH") ? atoi(getenv("KMH")) : -1;      // the car's speed, the same for the whole drive
#ifdef HUD264
    kombinav::g_hud264SpeedKmh = kmh;
    if (getenv("LIMIT")) kombinav::g_hud264LimitKmh = atoi(getenv("LIMIT"));   // the sign for the whole drive
#endif
    NavView v;
    Nav last;
    unsigned stepSeq = 0, posSeq = 0, samples = 0, camSamples = 0;
    char buf[1024];
    while (fgets(buf, sizeof(buf), f)) {
        std::string s(buf);
        while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r')) s.erase(s.size() - 1);
        if (s.find(" seq=") == std::string::npos) continue;
        const std::string t = s.substr(0, 8);
        double now = atoi(t.c_str()) * 3600 + atoi(t.c_str() + 3) * 60 + atoi(t.c_str() + 6);
        if (s.find(" t=") != std::string::npos) now = atof(field(s, " t=", " ").c_str());
        Nav n;
        n.seq = (unsigned)atoi(field(s, " seq=", " ").c_str());
        n.status = atoi(field(s, " st=", " ").c_str());
        n.type = atoi(field(s, " type=", " ").c_str());
        n.dist_m = atoll(field(s, " dist=", "/").c_str());
        n.dist_text = field(field(s, " dist=", "road="), "/", " ");
        n.unit = atoi(field(s, " u=", " ").c_str());
        n.road = field(s, " road=", " | type2");
        g_print = t >= from && t <= to;
        ++samples;
        cam.carSpeed(kmh);
        if (getenv("LIMIT")) cam.limit(atoi(getenv("LIMIT")));      // as if the list knew every camera
        Nav o = track ? cam.apply(n, now) : n;
        if (cam.camera()) ++camSamples;
        if (g_print)
            printf("%s in: type %d %sm '%s'  =>  type %d %s u%d '%s'\n", t.c_str(), n.type, n.dist_text.c_str(), n.road.c_str(),
                   o.type, o.dist_text.c_str(), o.unit, o.road.c_str());
        if (o.status != 1) { core.step(NULL, now, "guidance ended", true); last = Nav(); continue; }
        if (o.type != last.type || o.road != last.road) ++stepSeq;
        last = o;
        v = NavView();
        v.aa_type = o.type;
        v.road = o.road;
        v.dist_text = o.dist_text;
        v.aa_unit = o.unit;
        v.has_step_m = true;
        v.step_m = o.dist_m;
        v.pos_seq = ++posSeq;
        v.step_pos_seq = posSeq - 1;
        v.step_seq = stepSeq;
        core.step(&v, now, "", false);
    }
    printf("samples %u, with a camera %u, HUD batches %u, calls %u\n", samples, camSamples, port.batches, port.calls);
    return 0;
}
