// libHudMenu.so - "HUD" in iDrive's vehicle information: the settings of our HUD guidance (user 2027-01-01). Made like our nbt_diag_plugin.cpp
// (seen working in the car 12-15); the framework's declarations as found by Valentin Radu's nbt-android-auto, so GPL-3.0-only.
//
// Pages (make_page.py has the same numbers): 310 the settings, 311 the camera update's progress, 312 6WA or 6WB.
//   - the arrow's outline and the camera colour: HUD/menu.cfg, which hud264 reads twice a second; it shows a sample for 8 s
//     (RAM/nbt-hud-sample) when the car stands and nothing is guided
//   - the update and the 6WA / 6WB change: nbt_hudmenu does them, this page shows what it writes
// Started only with the file "armed"; a start that does not survive 2 minutes ("attempt" still there) leaves the app out, as myNBT's.
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
struct Inherit { uint32_t flags, group, mask[2], defaults[2], rest[16]; };   // QNX's struct inheritance
typedef char InheritSize[sizeof(Inherit) == 88 ? 1 : -1];
extern "C" int spawn(const char*, int, const int*, const Inherit*, char* const*, char* const*);
namespace bmw {
class IDispatcher; class Bundle; class IPluginApp;
template<class T> class BasicString {
public:
    BasicString(const T*);
    BasicString(const BasicString&);
    ~BasicString();
private:
    T* data_;
};
class Runnable { public: virtual ~Runnable() {} virtual void run() = 0; };
class Parcel { public: Parcel(bool); bool readBool(bool&) const; private: uint32_t storage_[8]; };
template<class R, class A1, class A2, class A3, class A4> struct Delegate { void* object; R (*stub)(void*, A1); };
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
class PluginApp {
public:
    PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&);
    ~PluginApp();
    bool start();
    void stop();
    void post(Runnable*, unsigned ms);
    void addHandler(unsigned state, unsigned event, const ActionDelegate&);
    void addHandler(unsigned action, const ActionDelegate&);
    void updateModel(unsigned model, const BasicString<unsigned short>&);
    void setProperty(unsigned component, unsigned property, const Parcel&);
private:
    uint32_t opaque_[1024];
};
}
#ifndef DIR   // the emulator's build sets its own
#define DIR "/var/opt/hmi/data/rw/Plugins/HudMenu/"
#endif
#ifndef AA
#define AA "/var/opt/hmi/data/rw/NbtAndroidAutoRT/"
#endif
#ifndef RAM
#define RAM "/fs/ram3/"
#endif
#define CFG AA "hud264/menu.cfg"
#define OUT RAM "nbt-hudmenu/"
namespace {
enum { kFocus = 1, kVisible = 3, kMain = 310, kUpdate = 311, kCluster = 312,
       kOutline = 3201, kColour = 3202, kStart = 3204, k6wa = 3205, k6wb = 3206,
       mOutline = 3301, mColour = 3302, mCluster = 3303, mInfo = 3304, mNote = 3305, mNow = 3306, mLine = 3310, cLine = 3110, LINES = 10 };
bmw::PluginApp* g_app;
bmw::Parcel *g_yes, *g_no;
int g_front;                 // the page in front, 0 = none
bool g_polling;
char g_shown[2048];
int g_object;                // the handlers' object: not used

bool exists(const char* p) { return access(p, F_OK) == 0; }
void touch(const char* p) { const int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd >= 0) { fsync(fd); close(fd); } }
void program(const char* a, const char* b)
{
    char libs[] = "LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib:/boot/lib";
    char paths[] = "PATH=/proc/boot:/bin:/usr/bin:/sbin:/usr/sbin:/boot/bin:/opt/bin:/opt/sys/bin";
    char* env[] = {libs, paths, 0};
    mkdir(RAM "nbt-hudmenu", 0755);
    const int out = open(OUT "log", O_WRONLY | O_CREAT | O_APPEND, 0644), nul = open("/dev/null", O_RDWR);
    if (nul >= 0) {
        int map[3] = {nul, out >= 0 ? out : nul, out >= 0 ? out : nul};
        Inherit inh;
        char* argv[] = {(char*)DIR "nbt_hudmenu", (char*)a, (char*)b, 0};
        memset(&inh, 0, sizeof(inh));
        inh.flags = 0x2007;                          // own process group, no signal blocked, defaults, no zombie
        inh.defaults[0] = inh.defaults[1] = 0xFFFFFFFFu;
        spawn(DIR "nbt_hudmenu", 3, map, &inh, argv, env);
        close(nul);
    }
    if (out >= 0) close(out);
}
void text(unsigned model, const char* s)             // UTF-8
{
    unsigned short w[128];
    int n = 0;
    while (*s && n < 127) {
        const unsigned char c = (unsigned char)*s++;
        unsigned v = c;
        int more = c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) v = c & (more == 2 ? 0x0F : 0x1F);
        for (; more && (*s & 0xC0) == 0x80; --more) v = v << 6 | (*s++ & 0x3F);
        w[n++] = (unsigned short)v;
    }
    w[n] = 0;
    g_app->updateModel(model, bmw::BasicString<unsigned short>(w));
}

// ---- the settings ----
struct Cfg { int outline, colour; char rest[256]; };   // rest: lines that are not ours to change (sign2=, sign3=)
Cfg readCfg()
{
    Cfg c = {1, 1, ""};
    FILE* f = fopen(CFG, "r");
    if (!f) return c;
    char l[64];
    int v;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "outline=%d", &v) == 1) c.outline = v != 0;
        else if (sscanf(l, "colour=%d", &v) == 1) c.colour = v >= 1 && v <= 3 ? v : 1;
        else if (strlen(c.rest) + strlen(l) < sizeof c.rest) strcat(c.rest, l);
    }
    fclose(f);
    return c;
}
bool writeCfg(const Cfg& c)
{
    FILE* f = fopen(CFG ".tmp", "w");
    if (!f) return false;
    bool ok = fprintf(f, "outline=%d\ncolour=%d\n%s", c.outline, c.colour, c.rest) > 0 && fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (fclose(f) != 0) ok = false;
    return ok && rename(CFG ".tmp", CFG) == 0;
}
bool is6wb() { return exists(AA "hud-6wb"); }
void row(unsigned model, const char* s, bool all)     // only what is new, so the list stays still
{
    static char last[5][128];
    char* l = last[model - mOutline];
    if (!all && !strcmp(l, s)) return;
    snprintf(l, sizeof last[0], "%s", s);
    text(model, s);
}
void showMain(bool all)
{
    const Cfg c = readCfg();
    char l[128];
    row(mOutline, c.outline ? "길안내 화살표 테두리: 있음" : "길안내 화살표 테두리: 없음", all);
    snprintf(l, sizeof l, "과속카메라 색상: 색상%d", c.colour);
    row(mColour, l, all);
    row(mCluster, is6wb() ? "계기판 종류: 6WB" : "계기판 종류: 6WA", all);
    unsigned date = 0, cams = 0, v;
    FILE* f = fopen(AA "hud264/cam-info.txt", "r");
    if (f) {
        char r[64];
        while (fgets(r, sizeof r, f)) { if (sscanf(r, "date=%u", &v) == 1) date = v; else if (sscanf(r, "cameras=%u", &v) == 1) cams = v; }
        fclose(f);
    }
    if (date && cams) snprintf(l, sizeof l, "카메라: %u.%u.%u, %u,%03u곳", date / 10000, date / 100 % 100, date % 100, cams / 1000, cams % 1000);
    else snprintf(l, sizeof l, "카메라 자료: 날짜를 알 수 없어요");
    row(mInfo, l, all);
    row(mNote, !exists(AA "hud264/hud264") ? "HUD 프로그램이 차에 없어요"
                : is6wb() ? "6WB는 테두리 설정이 없어요" : "정차 중에 HUD로 8초 보여요", all);
}
void sample(const char* what)
{
    FILE* f = fopen(RAM "nbt-hud-sample", "w");
    if (f) { fputs(what, f); fclose(f); }
    program("sample", 0);
}
void showLines(bool all)
{
    static char now[2048];
    const int fd = open(OUT "update.txt", O_RDONLY);
    int n = 0, used = 0;
    if (fd >= 0) { n = read(fd, now, sizeof(now) - 1); close(fd); }
    if (n <= 0) { strcpy(now, "이전 화면에서 눌러 시작해요"); n = strlen(now); }
    now[n] = 0;
    if (!all && !strcmp(now, g_shown)) return;
    strcpy(g_shown, now);
    for (char* l = now; *l && used < LINES;) {
        const size_t len = strcspn(l, "\n");
        char* next = l[len] ? l + len + 1 : l + len;
        l[len] = 0;
        text(mLine + used++, l);
        l = next;
    }
    for (int i = 0; i < LINES; ++i) g_app->setProperty(cLine + i, kVisible, i < used ? *g_yes : *g_no);
}
class Poll : public bmw::Runnable {
public:
    void run()
    {
        g_polling = false;
        if (!g_app || !g_front) return;
        if (g_front == kUpdate) showLines(false); else if (g_front == kMain) showMain(false);
        go();
    }
    void go() { if (!g_polling) { g_polling = true; g_app->post(this, 500); } }
};
class Survived : public bmw::Runnable { public: void run() { touch(DIR "proven"); unlink(DIR "attempt"); } };
Poll* g_poll;

bool focus(void* object, const bmw::Parcel& parcel)
{
    const int page = object == &g_yes ? kMain : object == &g_no ? kUpdate : kCluster;
    bool in = false;
    parcel.readBool(in);
    if (!g_app) return true;
    if (!in) { if (g_front == page) g_front = 0; return true; }
    g_front = page;
    if (page == kMain) showMain(true);
    else if (page == kUpdate) showLines(true);
    else text(mNow, is6wb() ? "지금은 6WB로 쓰고 있어요" : "지금은 6WA로 쓰고 있어요");
    g_poll->go();
    return true;
}
bool outline(void*, const bmw::Parcel&)
{
    Cfg c = readCfg();
    c.outline = !c.outline;
    if (g_app && writeCfg(c)) sample("arrow");
    if (g_app) showMain(true);
    return true;
}
bool colour(void*, const bmw::Parcel&)
{
    Cfg c = readCfg();
    c.colour = c.colour % 3 + 1;
    if (g_app && writeCfg(c)) sample("camera");
    if (g_app) showMain(true);
    return true;
}
bool update(void*, const bmw::Parcel&)               // the same press opens page 311
{
    if (!g_app) return true;                         // a second press while one runs: nbt_hudmenu itself says no
    mkdir(RAM "nbt-hudmenu", 0755);
    FILE* f = fopen(OUT "update.txt", "w");
    if (f) { fputs("시작하고 있어요\n", f); fclose(f); }
    program("update", 0);
    return true;
}
bool cluster(void* object, const bmw::Parcel&)       // back to page 310 with the same press
{
    const bool b = object == &g_front;
    if (g_app && b != is6wb()) program("cluster", b ? "6wb" : "6wa");
    return true;
}

bmw::IPluginApp* create(bmw::IDispatcher& d, const char* name, const bmw::Bundle& p, const bmw::Bundle& c)
{
    static const bmw::ActionDelegate f0 = {&g_yes, focus}, f1 = {&g_no, focus}, f2 = {&g_object, focus}, a0 = {&g_object, outline},
        a1 = {&g_object, colour}, a2 = {&g_object, update}, a3 = {&g_object, cluster}, a4 = {&g_front, cluster};
    if (g_app || !exists(DIR "armed") || exists(DIR "disabled") || exists("/fs/usb0/disable_aacp.txt") || exists("/fs/usb1/disable_aacp.txt")) return 0;
    if (!exists(DIR "proven")) {
        if (exists(DIR "attempt")) { touch(DIR "disabled"); return 0; }
        touch(DIR "attempt");
        if (!exists(DIR "attempt")) return 0;   // no mark, no protection: not started
    }
    g_yes = new bmw::Parcel(true);               // kept for good, as the runnables: the framework may still hold them
    g_no = new bmw::Parcel(false);
    g_poll = new Poll;
    g_app = new bmw::PluginApp(d, bmw::BasicString<char>(name), p, c);
    g_app->addHandler(kMain, kFocus, f0);
    g_app->addHandler(kUpdate, kFocus, f1);
    g_app->addHandler(kCluster, kFocus, f2);
    g_app->addHandler(kOutline, a0);
    g_app->addHandler(kColour, a1);
    g_app->addHandler(kStart, a2);
    g_app->addHandler(k6wa, a3);
    g_app->addHandler(k6wb, a4);
    g_app->start();
    g_app->post(new Survived, 120000);
    return reinterpret_cast<bmw::IPluginApp*>(g_app);
}
void destroy(bmw::IPluginApp* p)
{
    if (!g_app || reinterpret_cast<bmw::PluginApp*>(p) != g_app) return;
    bmw::PluginApp* a = g_app;
    g_app = 0;
    g_front = 0;
    if (exists(DIR "attempt")) unlink(DIR "attempt");   // ended in order: not a crash
    a->stop();
    delete a;
}
}
struct PluginAppInfo {
    uint16_t major, minor;
    const char *name, *vendor;
    bmw::IPluginApp* (*create)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*destroy)(bmw::IPluginApp*);
};
typedef char InfoSize[sizeof(PluginAppInfo) == 20 ? 1 : -1];
extern "C" { __attribute__((visibility("default"), used)) PluginAppInfo pluginAppInfo = {1, 0, "HudMenu", "NBT-Project", create, destroy}; }