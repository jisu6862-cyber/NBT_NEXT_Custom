// hud264_main.cpp - NBT-AAD's KombiNav + 6WA HUD driver (Sq00ky/Supra-iDrive6-Android-Auto v1.9.131, incl. PR #264)
// on a plain NBT (x86), next to JJ's Android Auto (nbt-android-auto 12.08).
//
// JJ decodes the phone's navigation (AA channel 10) into /fs/ram3/nbt-aa-native/nav.state. This program reads that file,
// turns it back into the AA messages NBT-AAD expects (0x8003 status, 0x8006 state, 0x8007 position) and hands them to
// KombiNav::navStatusCallback, exactly where NBT-AAD's own AA session would. KombiNav drives the HUD over MOST
// (HUDTerminal 82/00) through NBT-AAD's MOST client on JJ's plain-NBT DSI client.
//
// Not in nav.state, so not passed on: a roundabout's exit number (its exit angle is), the seconds to the maneuver (the
// approach rule then works by distance), more than one direction per lane, the destination.
//
// The limit of an announced camera comes from the police list (cam_limit.hpp): HUD264_CAMS=FILE, default
// /var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264/cameras.bin; without the file nothing changes.
//
// With a list that has directions (CAM3, the EVO map) the cameras are also announced by GPS alone while the phone guides, so
// CarPlay, which sends no camera, has them too (HUD264_CAM_GPS=0: off). Since 2026-12-23 (user) also without guidance or a phone
// (HUD264_CAM_IDLE=0: only while the phone guides).
//
// Speed-check sections (section.hpp, HUD264_SECTIONS=FILE, default sections.bin beside the cameras): from the start camera to the end
// camera the average speed so far is shown; the phone's next step takes the HUD when it is near.
//
// A camera only the phone knows shows the limit of the road at its place (road_limit.hpp, HUD264_ROADS=FILE, default roads.bin beside
// the cameras; user 2026-12-23), the camera picture only where the map has none.
//
// A 6WB cluster with a HUD (2026-12-25, own F10): KombiNav draws only on a 6WA. With --feed FILE this program draws nothing and
// needs no MOST: it writes what the HUD is to show, with the same rules (the guidance, or the camera / section with its limit
// and average), as a nav.state of its own with cam= and avg=, which nbt_cluster draws (its kFeed).
//
// usage: hud264 [--demo] [--state FILE] [--env FILE] [--feed FILE]
//   --demo    a fixed sequence of maneuvers (parked tests without a phone)
//   --env     KEY=VALUE lines applied before start (default /var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264.env)
// Defaults: NBT_CLUSTER=6wa, NBT_KOMBI_NAV=1 (the env file or the environment can change them).
// SIGTERM / SIGINT: clears the HUD and exits.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string>
#include <vector>

#include "cluster/nav_core.hpp"
#include "cluster/hud_menu.hpp"
#include "most/client.hpp"
#include "cam_track.hpp"
#include "cam_limit.hpp"
#include "cam_pick.hpp"
#include "section.hpp"
#include "road_limit.hpp"

namespace {

volatile sig_atomic_t g_quit = 0;
void onSignal(int) { g_quit = 1; }

nbt::most::Client g_most;
nbt::kombinav::KombiNav g_nav;

double nowS() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

void sleepMs(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

// HUD264_TAP=1: every message we receive from the KOMBI (0101), of FBlock 82, or addressed to us (first 300)
int g_tapLeft = 0;
void tapLog(const nbt::most::View& m, nbt::most::MsgClass, void*) {
    if (g_tapLeft <= 0) return;
    unsigned self = g_most.selfAddress();
    if (m.src != 0x0101 && m.fblock != 0x82 && m.dst != self) return;
    --g_tapLeft;
    char hex[64];
    size_t n = m.len < 20 ? m.len : 20, k = 0;
    for (size_t i = 0; i < n; ++i) k += snprintf(hex + k, sizeof(hex) - k, "%02x", m.data[i]);
    hex[k] = 0;
    printf("[TAP] %04X->%04X %02X/%02X fkt=%03X op=%X tx=%u var=%u/%u tag=%u len=%u %s\n", m.src, m.dst, m.fblock, m.inst,
           m.fkt, m.op, m.txType, m.varTag, m.varVal, m.hdrTag, (unsigned)m.len, hex);
}

// JJ's session state: nav.state stays as it was when the phone goes away, so guidance counts only while
// /fs/ram3/nbt-aa-state says state=running (as hud-text.sh does). Read at most every 2 s.
bool aaRunning(double now) {
    static double last = -10;
    static bool running = false;
    if (now - last < 2.0) return running;
    last = now;
    running = false;
    int fd = open("/fs/ram3/nbt-aa-state", O_RDONLY);
    if (fd < 0) return running;
    char b[512];
    ssize_t n = read(fd, b, sizeof(b) - 1);
    close(fd);
    if (n > 0) { b[n] = 0; running = strstr(b, "state=running") != NULL; }
    return running;
}

// The car's speed in km/h from JJ's trip file (driving.speedActual {"speedActual":106}), -1 when it is older than 10 s or
// not there. Read at most once a second.
int carSpeed(double now) {
    static double last = -10, good = -100;
    static int kmh = -1;
    if (now - last < 1.0) return kmh;
    last = now;
    int fd = open("/fs/ram3/nbt-aa-trip", O_RDONLY);
    if (fd >= 0) {
        struct stat st;
        const bool fresh = fstat(fd, &st) == 0 && time(NULL) - st.st_mtime <= 10;
        char b[2048];
        ssize_t n = read(fd, b, sizeof(b) - 1);
        close(fd);
        const char* p = NULL;
        if (fresh && n > 0) { b[n] = 0; p = strstr(b, "\"speedActual\":"); }
        if (p) {
            const int v = atoi(p + 14);
            if (v >= 0 && v <= 300) { kmh = v; good = now; }
        }
    }
    if (now - good > 10) kmh = -1;
    return kmh;
}

// ---- protobuf writer (just what the three messages need) ----
typedef std::vector<uint8_t> Buf;
void pbVarint(Buf& b, unsigned long long v) {
    while (v >= 0x80) { b.push_back((uint8_t)(v | 0x80)); v >>= 7; }
    b.push_back((uint8_t)v);
}
void pbInt(Buf& b, unsigned field, long long v) { pbVarint(b, field << 3); pbVarint(b, (unsigned long long)v); }
void pbBytes(Buf& b, unsigned field, const Buf& d) {
    pbVarint(b, (field << 3) | 2);
    pbVarint(b, d.size());
    b.insert(b.end(), d.begin(), d.end());
}
void pbStr(Buf& b, unsigned field, const std::string& s) { pbBytes(b, field, Buf(s.begin(), s.end())); }

// --feed: nav.state's lines this program does not know (a roundabout's exits and exit number, src), passed on with its type
const char* g_feed = NULL;
std::string g_extra;
int g_extraType = -100;

// ---- the navigation as JJ writes it ----
// struct Nav: cam_track.hpp
bool readState(const char* path, Nav& n) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return false;
    char buf[1024];
    ssize_t len = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (len <= 0) return false;
    buf[len] = 0;
    Nav out;
    std::string extra;
    char* save = NULL;
    for (char* line = strtok_r(buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char* k = line;
        const char* v = eq + 1;
        if (!strcmp(k, "seq")) out.seq = (unsigned)strtoul(v, NULL, 10);
        else if (!strcmp(k, "status")) out.status = atoi(v);
        else if (!strcmp(k, "type")) out.type = atoi(v);
        else if (!strcmp(k, "angle")) out.angle = strtoll(v, NULL, 10);
        else if (!strcmp(k, "has_angle")) out.has_angle = atoi(v) != 0;
        else if (!strcmp(k, "dist_m")) out.dist_m = strtoll(v, NULL, 10);
        else if (!strcmp(k, "dist_text")) out.dist_text = v;
        else if (!strcmp(k, "unit")) out.unit = atoi(v);
        else if (!strcmp(k, "road")) out.road = v;
        else if (!strcmp(k, "type2")) out.type2 = atoi(v);
        else if (!strcmp(k, "road2")) out.road2 = v;
        else if (!strcmp(k, "lanes")) out.lanes = v;
        else if (g_feed) extra += std::string(k) + "=" + v + "\n";
    }
    if (g_feed) { g_extra = extra; g_extraType = out.type; }
    n = out;
    return true;
}

// one step {1 maneuver {1 type, 3 exit_angle}, 2 road {1 name}, 3 lanes[] {1 directions[] {1 shape, 2 highlighted}}}
Buf stepMsg(int type, bool has_angle, long long angle, const std::string& road, const std::string& lanes) {
    Buf step, man, rd;
    pbInt(man, 1, type);
    if (has_angle) pbInt(man, 3, angle);
    pbBytes(step, 1, man);
    pbStr(rd, 1, road);
    pbBytes(step, 2, rd);
    // JJ's lanes: "4h,1o,1o" left to right, one direction per lane: AA shape number, h = highlighted, o = other
    size_t i = 0;
    while (i < lanes.size()) {
        size_t j = lanes.find(',', i);
        if (j == std::string::npos) j = lanes.size();
        std::string t = lanes.substr(i, j - i);
        i = j + 1;
        if (t.empty()) continue;
        int shape = atoi(t.c_str());
        bool hl = t[t.size() - 1] == 'h';
        Buf dir, lane;
        pbInt(dir, 1, shape);
        if (hl) pbInt(dir, 2, 1);
        pbBytes(lane, 1, dir);
        pbBytes(step, 3, lane);
    }
    return step;
}

void sendStatus(int status) {
    Buf b;
    pbInt(b, 1, status);
    nbt::kombinav::KombiNav::navStatusCallback(0x8003, &b[0], b.size(), &g_nav);
}

void sendState(const Nav& n) {
    Buf b;
    pbBytes(b, 1, stepMsg(n.type, n.has_angle, n.angle, n.road, n.lanes));
    if (n.type2 >= 0) pbBytes(b, 1, stepMsg(n.type2, false, 0, n.road2, std::string()));
    nbt::kombinav::KombiNav::navStatusCallback(0x8006, &b[0], b.size(), &g_nav);
}

// {1 step_distance {1 distance {1 meters, 2 display_value, 3 display_units}}}
void sendPosition(const Nav& n) {
    Buf d, sd, b;
    if (n.dist_m >= 0) pbInt(d, 1, n.dist_m);
    pbStr(d, 2, n.dist_text);
    if (n.unit > 0) pbInt(d, 3, n.unit);
    pbBytes(sd, 1, d);
    pbBytes(b, 1, sd);
    nbt::kombinav::KombiNav::navStatusCallback(0x8007, &b[0], b.size(), &g_nav);
}

// --feed: on = something to show; cam = the sign's limit (0 none, 1 not known), avg = the average (-1 none). Written when it
// changes and every 2 s (nbt_cluster takes a file older than 15 s for nothing)
void feedOut(bool on, const Nav& n, int cam, int avg, double now) {
    if (avg < 1) avg = -1;   // the first second of a section has no average yet
    static std::string last;
    static double at = -10;
    std::string s = "status=2\n";
    if (on) {
        char b[256];
        snprintf(b, sizeof(b), "status=%d\ntype=%d\nangle=%lld\nhas_angle=%d\ndist_m=%lld\nunit=%d\ntype2=%d\ncam=%d\navg=%d\n", n.status, n.type,
                 n.angle, n.has_angle ? 1 : 0, n.dist_m, n.unit, n.type2, cam, avg);
        s = b;
        snprintf(b, sizeof(b), "colour=%d\n", nbt::hudMenu().colour);   // the 6WB program's sign
        s += b;
        s += "dist_text=" + n.dist_text + "\nroad=" + n.road;
        if (cam > 0 && avg >= 0) { snprintf(b, sizeof(b), " 평균 %d", avg); s += b; }
        s += "\nroad2=" + n.road2 + "\nlanes=" + n.lanes + "\n";
        if (cam <= 0 && n.type == g_extraType) s += g_extra;
    }
    if (s == last && now - at < 2) return;
    last = s;
    at = now;
    const std::string tmp = std::string(g_feed) + ".tmp";
    FILE* f = fopen(tmp.c_str(), "w");
    if (!f) return;
    const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    if (fclose(f) == 0 && ok) rename(tmp.c_str(), g_feed);
}

// A choice made on iDrive's page "HUD" is shown for 8 s (the page writes the file: "arrow" or "camera"), so it can be seen without a
// route. Only while the car stands and nothing else is to be shown.
const char* const kSample = "/fs/ram3/nbt-hud-sample";
int sampleDue() {                                     // 0 none, 1 arrow, 2 camera
    struct stat st;
    const char* p = getenv("HUD264_SAMPLE") ? getenv("HUD264_SAMPLE") : kSample;
    if (stat(p, &st) != 0) return 0;
    const long age = (long)(time(NULL) - st.st_mtime);
    if (age < 0 || age > 8) return 0;
    char c = 0;
    FILE* f = fopen(p, "r");
    if (!f) return 0;
    const bool ok = fread(&c, 1, 1, f) == 1;
    fclose(f);
    return !ok ? 0 : c == 'c' ? 2 : c == 'a' ? (age < 4 ? 1 : 3) : 0;   // the arrow far away, then near
}
void sampleNav(int kind, int colour, Nav& n) {
    n.seq = 2000000 + kind + 10 * colour;
    n.status = 1;
    n.type = kind == 2 ? 36 : 8;
    n.has_angle = false; n.angle = 0; n.type2 = -1;
    n.road = kind == 2 ? "색상 미리보기" : "화살표 미리보기";
    n.dist_m = kind == 2 ? 300 : kind == 1 ? 850 : 60;
    n.dist_text = kind == 2 ? "300" : kind == 1 ? "850" : "60";
    n.unit = 1;
}

bool stepChanged(const Nav& a, const Nav& b) {
    return a.type != b.type || a.has_angle != b.has_angle || a.angle != b.angle || a.road != b.road ||
           a.lanes != b.lanes || a.type2 != b.type2 || a.road2 != b.road2;
}

void applyEnvFile(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char* p = line;
        while (*p == ' ' || *p == '\t') ++p;
        if (*p == '#' || *p == '\n' || !*p) continue;
        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        char* v = eq + 1;
        size_t l = strlen(v);
        while (l && (v[l - 1] == '\n' || v[l - 1] == '\r' || v[l - 1] == ' ')) v[--l] = 0;
        setenv(p, v, 1);
        printf("[hud264] env %s=%s (%s)\n", p, v, path);
    }
    fclose(f);
}

// Parked test without a phone: a few maneuvers, 4 s each, with distances counting down.
struct Demo { int type; bool has_angle; int angle; const char* road; const char* lanes; };
const Demo kDemo[] = {
    { 8, false, 0, "TEST turn right", "2o,2o,6h" },          // TURN_NORMAL_RIGHT, lanes straight/straight/right
    { 7, false, 0, "TEST turn left", "5h,2o,2o" },
    { 4, false, 0, "TEST keep right", "" },
    { 35, true, 90, "TEST roundabout", "" },                  // ROUNDABOUT_ENTER_AND_EXIT_CCW (right-hand traffic), 90 deg
    { 26, false, 0, "TEST fork right", "2o,4h" },
    { 36, false, 0, "TEST straight", "" },
    { 11, false, 0, "TEST U-turn", "9h,2o" },
    { 39, false, 0, "TEST destination", "" },
};

// --panel-test: the camera's screen in every way it can look, 10 s each, for a photo (parked; evocam.ps1 test)
struct PanelDemo { int type, limit, avg; const char* road; const char* dist; int m, unit; const char* pic; };
const PanelDemo kPanelDemo[] = {
    { 8, 0, -1, "1 길안내", "850", 850, 1, "0" },
    { 36, 60, -1, "2 신호과속", "490", 490, 1, "0" },
    { 36, 1, -1, "3 박스형", "420", 420, 1, "0" },
    { 36, 110, -1, "4 구간단속 시작", "820", 820, 1, "0" },
    { 36, 110, 104, "5 구간단속", "5.7", 5700, 3, "0" },
};

// --colour-test: the colour picture (sign_pic.hpp) in every way it can be shown, 10 s each, for photos (parked; colour.ps1 test)
const PanelDemo kColourDemo[] = {
    { 36, 60, -1, "1 지금 표지", "490", 490, 1, "0" },
    { 36, 60, -1, "2 색상표", "490", 490, 1, "4" },
    { 36, 60, -1, "3 신호과속", "490", 490, 1, "1" },
    { 36, 60, -1, "4 신호과속", "490", 490, 1, "2" },
    { 36, 60, -1, "5 신호과속", "490", 490, 1, "3" },
    { 8, 0, -1, "6 길안내", "850", 850, 1, "0" },
    { 36, 110, 104, "7 구간단속", "5.7", 5700, 3, "1" },
    { 36, 110, 104, "8 구간단속", "5.7", 5700, 3, "2" },
};

} // namespace

namespace nbt { namespace kombinav { volatile int g_hud264SpeedKmh = -1; volatile int g_hud264LimitKmh = 0; volatile int g_hud264Avg = -1; volatile int g_hud264EndNow = 0; } }

int main(int argc, char** argv) {
    const char* statePath = "/fs/ram3/nbt-aa-native/nav.state";
    const char* envPath = "/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264.env";
    bool demo = false, panelTest = false, colourTest = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--demo")) demo = true;
        else if (!strcmp(argv[i], "--panel-test")) demo = panelTest = true;
        else if (!strcmp(argv[i], "--colour-test")) demo = panelTest = colourTest = true;
        else if (!strcmp(argv[i], "--state") && i + 1 < argc) statePath = argv[++i];
        else if (!strcmp(argv[i], "--env") && i + 1 < argc) envPath = argv[++i];
        else if (!strcmp(argv[i], "--feed") && i + 1 < argc) g_feed = argv[++i];
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("[hud264] NBT-AAD v1.9.131 KombiNav/6WA HUD on plain NBT, input %s%s\n", demo ? "demo" : statePath,
           demo ? "" : " (JJ)");
    applyEnvFile(envPath);
    setenv("NBT_CLUSTER", "6wa", 0);
    setenv("NBT_KOMBI_NAV", "1", 0);
    signal(SIGTERM, onSignal);
    signal(SIGINT, onSignal);
    signal(SIGPIPE, SIG_IGN);

    if (getenv("HUD264_TAP") && atoi(getenv("HUD264_TAP")) == 1) { g_tapLeft = 300; g_most.setTap(&tapLog, NULL); }
    if (g_feed) printf("[hud264] writes %s for nbt_cluster (6WB), draws nothing itself\n", g_feed);
    else {
        g_nav.start(&g_most);
        if (!g_most.start("HUD264_MOST"))
            printf("[hud264] MOST client did not start: nothing can be drawn\n");
        printf("[hud264] cluster driver: %s\n", g_nav.clusterName());
    }

    Nav last;
    bool haveLast = false;
    unsigned rawSeq = 0;
    CamTrack cam;
    CamDb cams;
    const char* camPath = getenv("HUD264_CAMS");
    if (!camPath) camPath = "/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264/cameras.bin";
    const bool haveCams = !demo && cams.load(camPath);
    printf("[limit] %u cameras from %s\n", (unsigned)cams.size(), camPath);
    {                                                 // sizes of the camera's picture, put right on the car (cam_panel.hpp)
        const std::string f(camPath);
        applyEnvFile((f.substr(0, f.rfind('/') + 1) + "panel.env").c_str());
    }
    CamLimit lim(cams);
    CamRank rank(cams);
    CamPick pick;
    TurnHide turnHide;
    double stepOdo = 0;                               // metres driven when the phone last sent its step
    const bool gpsCams = haveCams && cams.directions() && !(getenv("HUD264_CAM_GPS") && atoi(getenv("HUD264_CAM_GPS")) == 0);
    const bool idleCams = gpsCams && !(getenv("HUD264_CAM_IDLE") && atoi(getenv("HUD264_CAM_IDLE")) == 0);
    if (gpsCams) printf("[limit] the list has directions: cameras by GPS %s\n", idleCams ? "always" : "while the phone guides");
    SecDb secs;
    std::string secPath = getenv("HUD264_SECTIONS") ? getenv("HUD264_SECTIONS") : camPath;
    if (!getenv("HUD264_SECTIONS")) secPath = secPath.substr(0, secPath.rfind('/') + 1) + "sections.bin";
    const bool haveSecs = gpsCams && secs.load(secPath.c_str(), cams);
    if (gpsCams) printf("[section] %u sections from %s\n", (unsigned)secs.size(), secPath.c_str());
    SecRun run(secs, cams, rank);
    RoadLimit roads;
    std::string roadPath = getenv("HUD264_ROADS") ? getenv("HUD264_ROADS") : camPath;
    if (!getenv("HUD264_ROADS")) roadPath = roadPath.substr(0, roadPath.rfind('/') + 1) + "roads.bin";
    if (haveCams) printf("[road] limits from %s: %s\n", roadPath.c_str(), roads.load(roadPath.c_str()) ? "yes" : "no");
    bool secShow = false;
    double odo = 0, odoT = nowS();                    // metres driven
    NavGps gps;
    std::string lastSlots;
    double lastPoll = 0;
    unsigned fixes = 0;
    int lastLimit = 0;
    int lastStatus = -1;
    double lastHealth = nowS();
    unsigned demoStep = 0;
    double demoT0 = nowS();
    bool gpsMode = false;                             // showing the phone's camera with the list's limit
    Nav guided;                                       // the phone's step after CamTrack
    unsigned feedSeq = 0;
    bool haveFeed = false;
    bool latOn = false, latBlock = false;                // a camera kept until it is reached (2026-12-13)
    double latD0 = 0, latDriven = 0, latT = 0, latStart = 0, latBlockM = 0;
    int latKmh = 0, roadKmh = 0;
    double roadT = 0;
    bool latList = false;                             // the limit is the list camera's, not the road's
    std::string latKind;
    const double camEndM = getenv("HUD264_CAM_END_M") ? atof(getenv("HUD264_CAM_END_M")) : 30;
    std::string menuPath(camPath);
    menuPath = menuPath.substr(0, menuPath.rfind('/') + 1) + "menu.cfg";
    double lastMenu = -10;
    int sample = 0;
    unsigned gpsSeq = 1000000;
    long long gpsDist = -1;
    int gpsKmh = 0;
    std::string gpsKind;
    const int testLimit = getenv("HUD264_LIMIT_TEST") ? atoi(getenv("HUD264_LIMIT_TEST")) : 0;
    if (testLimit) printf("[limit] HUD264_LIMIT_TEST: the sign shows %d always\n", testLimit);
    nbt::kombinav::g_hud264LimitKmh = testLimit;
    while (!g_quit) {
        double now = nowS();
        if (now - lastHealth >= 60) { if (!g_feed) { g_most.logHealth(); g_nav.logHealth(); } lastHealth = now;
            if (haveCams) { printf("[limit] %u positions in 60 s\n", fixes); fixes = 0; } }
        if (!demo && now - lastMenu >= 0.5) {             // iDrive's page "HUD"
            lastMenu = now;
            if (nbt::hudMenu().read(menuPath.c_str())) {
                printf("[menu] outline %d, colour %d\n", nbt::hudMenu().outline, nbt::hudMenu().colour);
                haveLast = false;
            }
            Nav g;
            sample = sampleDue();
            if (sample && (carSpeed(now) >= 5 || (now - rank.lastFix() < 3 && rank.speedKmh() >= 8) ||
                           (aaRunning(now) && readState(statePath, g) && (g.status == 1 || g.status == 3)))) sample = 0;
        }
        if (haveCams) {
            lim.announced(cam.cameraM(now));
            if (now - lastPoll >= 0.25) {
                lastPoll = now;
                Fix p;
                if (gps.poll(now, p)) {
                    ++fixes;
                    lim.fix(p, now);
                    roads.fix(p, now);
                    const int kmh = carSpeed(now);
                    rank.fix(p, now);
                    if (haveSecs) run.fix(p, now, kmh);
                    rank.decide(kmh);
                    std::string s;                    // slots 1..4 (distance to 100 m), logged when they change
                    for (size_t k = 0; k < rank.slots().size(); ++k) {
                        char b[96];
                        const size_t ix = rank.slots()[k].idx;
                        snprintf(b, sizeof(b), " %u:%dm/%d/%s", (unsigned)k + 1, (int)(rank.slots()[k].d / 100) * 100,
                                 cams.at(ix).limit, cams.kindText(ix).c_str());
                        s += b;
                    }
                    if (s != lastSlots) {
                        lastSlots = s;
                        printf("[rank] %.1f %d km/h (GPS %.0f) slots:%s\n", now, kmh, rank.speedKmh(), s.empty() ? " none" : s.c_str());
                    }
                    // 2026-12-11: the mobile-camera and car-speed rules were rolled back at the user's request
                    // (snapshot-1211-idle-and-limitfix).
                    if (cam.camera()) lim.camera(cam.cameraM(now), kmh > 0 ? kmh / 3.6 : 0);
                    if (cam.camera()) printf("[limit] camera in %.0f m: %u fit, limit %d\n", cam.cameraM(now), (unsigned)lim.candidates(), lim.limit());
                }
            }
            if (lim.limit() != lastLimit) { lastLimit = lim.limit(); cam.limit(lastLimit); }
            else if (!lastLimit) cam.limit(0);
        }
        Nav n;
        if (panelTest) {
            const double t = now - demoT0;
            const unsigned k = (unsigned)(t / 10);
            const PanelDemo& d = colourTest ? kColourDemo[k % (sizeof(kColourDemo) / sizeof(kColourDemo[0]))]
                                            : kPanelDemo[k % (sizeof(kPanelDemo) / sizeof(kPanelDemo[0]))];
            n.seq = (unsigned)(t * 2) + 1;
            n.status = 1;
            n.type = d.type;
            n.has_angle = false;
            n.angle = 0;
            n.road = d.road;
            n.type2 = -1;
            n.dist_m = d.m;
            n.dist_text = d.dist;
            n.unit = d.unit;
            if (!demoStep || k + 1 != demoStep) {
                demoStep = k + 1;
                setenv("HUD264_SIGN_PIC", d.pic, 1);
                nbt::kombinav::g_hud264LimitKmh = d.limit;
                nbt::kombinav::g_hud264Avg = d.avg;
                printf("[hud264] panel test %s\n", d.road);
            }
        } else if (demo) {
            double t = now - demoT0;
            unsigned k = (unsigned)(t / 4.0);
            const Demo& d = kDemo[k % (sizeof(kDemo) / sizeof(kDemo[0]))];
            n.seq = (unsigned)(t * 2) + 1;
            n.status = 1;
            n.type = d.type;
            n.has_angle = d.has_angle;
            n.angle = d.angle;
            n.road = d.road;
            n.lanes = d.lanes;
            n.type2 = -1;
            n.dist_m = 400 - (long long)((t - k * 4.0) * 90);
            char b[16];
            snprintf(b, sizeof(b), "%lld", n.dist_m);
            n.dist_text = b;
            n.unit = 1;   // metres
            if (k != demoStep) { demoStep = k; printf("[hud264] demo step %u: type %d %s\n", k, d.type, d.road); }
        } else if (sample) {
            sampleNav(sample, nbt::hudMenu().version, n);
            if (!gpsMode) { haveLast = false; printf("[menu] sample on the HUD\n"); }
            gpsMode = true;                               // goes at once when it is over, as a camera
            latOn = latBlock = haveFeed = secShow = false;
            pick.reset();
            cam.reset();
            nbt::kombinav::g_hud264LimitKmh = sample == 2 ? 60 : 0;
            nbt::kombinav::g_hud264Avg = -1;
        } else {
            // 2026-12-12 (user, after the road test): a camera only while Android Auto guides AND the phone announces it
            // (the navigation app knows the direction; the police list has none, so GPS alone showed intersection cameras
            // facing other approaches). Its limit and kind come from the police list (CamLimit at the phone's distance);
            // the HUD shows them (kind in the text line, the limit as the ring sign, the phone's distance) instead of the
            // guidance, down to HUD264_CAM_END_M (30 m), then the guidance again. No match in the list: the guidance with
            // the phone's camera text, as before.
            const bool guiding = aaRunning(now) && readState(statePath, n) && (n.status == 1 || n.status == 3);
            double gpsM = -1, carV = carSpeed(now);          // the map's camera ahead: metres left
            size_t gpsIdx = 0;
            if (carV < 0) carV = rank.speedKmh() > 0 ? rank.speedKmh() : 0;
            if (now - odoT < 3) odo += carV / 3.6 * (now - odoT);
            odoT = now;
            // metres to the phone's next step now: what is driven since its last message taken off. After kSilentM without one (the
            // app sends nothing more, or only seldom) the step says nothing about the cameras any more
            static const double kSilentM = 250;
            double gone = odo - stepOdo;
            const double stepM = guided.dist_m < 0 || gone > kSilentM ? -1 : guided.dist_m > gone ? guided.dist_m - gone : gone < 60 ? 0 : -1;
            if (gpsCams && (guiding || idleCams) && now - rank.lastFix() < CamRank::kGapS && rank.announced(gpsIdx, gpsM)) {
                gpsM -= carV / 3.6 * (now - rank.lastFix());
                if (gpsM < 0) gpsM = 0;
                if (guiding && haveFeed && turnHide.hide((int)gpsIdx, guided.type, stepM, gpsM, now)) gpsM = -1;
            } else { gpsM = -1; if (!rank.announced(gpsIdx, gone)) turnHide.reset(); }
            const bool secUp = haveSecs && run.shown() && (guiding || idleCams);
            if (!guiding && gpsM < 0 && !secUp) {
                pick.reset();
                secShow = false;
                nbt::kombinav::g_hud264Avg = -1;
                if (haveLast) nbt::kombinav::g_hud264EndNow = gpsMode;   // a camera goes at once, the guidance after its 8 s
                if (g_feed) feedOut(false, n, 0, -1, now);
                else if (lastStatus != 2 && haveLast) { sendStatus(2); lastStatus = 2; }
                if (gpsMode) printf("[limit] camera over (guidance ended)\n");
                gpsMode = false;
                latOn = latBlock = false;
                haveLast = false;
                haveFeed = false;
                cam.reset();
                nbt::kombinav::g_hud264LimitKmh = testLimit;
                sleepMs(200);
                continue;
            }
            if (!guiding) {                               // a camera without guidance (HUD264_CAM_IDLE)
                latOn = latBlock = false; haveFeed = false; cam.reset();
            } else if (!haveFeed || n.seq != feedSeq) {   // every phone message goes through CamTrack, whatever is shown
                feedSeq = n.seq;
                stepOdo = odo;
                haveFeed = true;
                const int kmh = carSpeed(now);
                nbt::kombinav::g_hud264SpeedKmh = kmh;
                cam.carSpeed(kmh);
                guided = cam.apply(n, now);
                printf("[nav] %.1f %d km/h seq=%u st=%d type=%d dist=%lld/%s u=%d road=%s lanes=%s -> type=%d %s u=%d '%s'\n", now, kmh, n.seq,
                       n.status, n.type, n.dist_m, n.dist_text.c_str(), n.unit, n.road.c_str(), n.lanes.c_str(),
                       guided.type, guided.dist_text.c_str(), guided.unit, guided.road.c_str());
            }
            // 2026-12-13 (user): once the phone has announced a camera that the list knows, it stays on the HUD until the
            // car has driven the announced distance (to HUD264_CAM_END_M before it), even when the phone stops sending it.
            // The distance driven: the car's speed over time (the positions' speed without it); a newer distance from the
            // phone for the same camera puts the remaining distance right. Over at the end distance, when the guidance
            // ends, after 300 m more than announced, or after 10 minutes.
            bool camShow = false;
            Nav c;
            {
                const double pm = cam.cameraM(now);                         // the phone's distance now, -1 = no camera
                double v = carSpeed(now);
                if (v < 0) v = rank.speedKmh() > 0 ? rank.speedKmh() : 0;
                if (latOn) {
                    const double dt = now - latT;
                    if (dt > 0 && dt < 3) latDriven += v / 3.6 * dt;
                    latT = now;
                    double remain = latD0 - latDriven;
                    if (pm >= 0 && pm < remain + 150 && pm > remain - 250) { // the same camera: the phone's distance counts
                        latD0 = pm + latDriven; remain = pm;
                        if (haveCams && lim.pickIdx() >= 0 && lim.limit() > 0 && (!latList || lim.limit() != latKmh)) {   // the list's limit came
                            latKmh = lim.limit();
                            latList = true;
                            printf("[limit] camera's limit from the list: %d\n", latKmh);
                        }
                    }
                    if (!latList && now - roadT >= 1) {                     // its place is known better as it comes nearer
                        roadT = now;
                        roadKmh = roads.limit(remain);
                    }
                    if (!latList && roadKmh > 0 && roadKmh != latKmh) {
                        latKmh = roadKmh;
                        printf("[limit] camera not in the list: the road's limit %d\n", latKmh);
                    }
                    const char* why = remain <= camEndM ? "reached" : latDriven > latD0 + 300 ? "driven past"
                                    : now - latStart > 600 ? "10 minutes" : NULL;
                    if (why) {
                        printf("[limit] camera %s: %.0f m driven of %.0f\n", why, latDriven, latD0);
                        latOn = false;
                        latBlock = true;                                    // not this camera again
                        latBlockM = pm;
                    }
                }
                if (latBlock && (pm < 0 || pm > latBlockM + 150)) latBlock = false;   // gone, or the next camera
                // 2026-12-13 22:05 (user): every camera the phone announces. In the list: its limit; not in it: the road's
                // (user 2026-12-23); neither: the camera picture (1 = kombinav::kCameraIcon, limit_sign.hpp).
                if (guiding && !latOn && !latBlock && cam.camera() && pm > camEndM) {
                    latOn = true; latD0 = pm; latDriven = 0; latT = latStart = now;
                    latList = haveCams && lim.pickIdx() >= 0 && lim.limit() > 0;
                    roadT = now;
                    roadKmh = latList ? 0 : roads.limit(pm);
                    latKmh = latList ? lim.limit() : roadKmh > 0 ? roadKmh : 1;
                    latKind.clear();                                        // the phone's own name; no comma or dot
                    for (size_t q = 0; q < cam.cameraName().size(); ++q)
                        if (cam.cameraName()[q] != ',' && cam.cameraName()[q] != '.') latKind += cam.cameraName()[q];
                    if (latKind.empty()) latKind = "카메라";
                    printf("[limit] camera latched: %.0f m, limit %d%s, '%s'\n", pm, latKmh, latList ? "" : latKmh > 1 ? " (the road's)" : " (not known)", latKind.c_str());
                }
            }
            const CamPick::Src src = pick.choose(latOn ? latD0 - latDriven : -1, gpsM, odo, camEndM);
            const bool secNow = secUp && !(guiding && haveFeed && run.active() && stepFirst(guided.type, stepM, run.limit()) &&
                                           stepM < run.leftM(now, carV));
            if (secNow != secShow) {
                secShow = secNow;
                haveLast = false;
                printf("[section] %s\n", secNow ? "the HUD shows it" : run.shown() ? "the phone's next step is near: the guidance" : "not shown any more");
            }
            int avg = -1;
            if (src != CamPick::kNone || secNow) {
                const bool byGps = src == CamPick::kGps;
                const double m = secNow ? run.leftM(now, carV) : byGps ? gpsM : latD0 - latDriven;
                const int kmh = secNow ? run.limit() : byGps ? cams.at(gpsIdx).limit : latKmh;
                const std::string kind = secNow ? "구간단속" : byGps ? cams.kindText(gpsIdx) : latKind;
                if (secNow) avg = run.averageKmh(now, carV);
                char b[64];
                if (m < 1000) {
                    c.dist_m = m < 10 ? 10 : (long long)(m / 10) * 10;
                    snprintf(b, sizeof(b), "%lld", c.dist_m);
                    c.unit = 1;
                } else {
                    const int t = (int)(m / 100 + 0.5);   // tenths of a km
                    c.dist_m = t * 100;
                    snprintf(b, sizeof(b), "%d.%d", t / 10, t % 10);
                    c.unit = 3;
                }
                c.dist_text = b;
                if (!gpsMode || c.dist_m != gpsDist || kmh != gpsKmh || kind != gpsKind) {
                    ++gpsSeq; gpsDist = c.dist_m; gpsKmh = kmh; gpsKind = kind;
                }
                c.seq = gpsSeq;
                c.status = 1;
                c.type = 36;                          // straight; the picture is the limit sign instead
                c.road = kind;
                camShow = true;
            }
            if (camShow != gpsMode) {                 // the other picture: a new step, nothing carried over
                printf("[limit] %s\n", camShow ? src == CamPick::kGps ? "camera by GPS: the HUD shows it"
                       : "camera announced by the phone: the HUD shows it instead of the guidance"
                                               : "camera over: the guidance again");
                gpsMode = camShow;
                haveLast = false;
            }
            n = camShow ? c : guided;
            nbt::kombinav::g_hud264LimitKmh = testLimit ? testLimit : camShow ? gpsKmh : 0;
            nbt::kombinav::g_hud264Avg = avg;
        }
        if (g_feed) feedOut(n.status == 1 || n.status == 3, n, nbt::kombinav::g_hud264LimitKmh, nbt::kombinav::g_hud264Avg, now);
        if (!haveLast || n.seq != rawSeq) {
            rawSeq = n.seq;
            const Nav raw = n;
            (void)raw;
            if (gpsMode) {

                printf("[gps-cam] %.1f %d km/h camera %s %s, limit %d, %s, average %d\n", now, carSpeed(now), n.dist_text.c_str(),
                       n.unit == 1 ? "m" : "km", gpsKmh, n.road.c_str(), (int)nbt::kombinav::g_hud264Avg);
            }
            if (!g_feed && n.status != lastStatus && n.status > 0) { sendStatus(n.status); lastStatus = n.status; }
            if (!g_feed && (n.status == 1 || n.status == 3)) {
                if (!haveLast || stepChanged(n, last)) sendState(n);
                if (!haveLast || n.dist_m != last.dist_m || n.dist_text != last.dist_text || n.unit != last.unit ||
                    stepChanged(n, last))
                    sendPosition(n);
            }
            last = n;
            haveLast = true;
        }
        sleepMs(demo ? 250 : 100);
    }
    printf("[hud264] stopping: clearing the HUD\n");
    if (g_feed) unlink(g_feed);                       // nbt_cluster goes on with the phone's nav.state
    else g_nav.stop();
    printf("[hud264] done\n");
    return 0;
}
