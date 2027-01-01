// A pretend iDrive: the framework functions libHudMenu.so uses, with the same names. -DLIB: the library; else the program that loads the
// plugin and plays a script:  open <state> | leave <state> | press <action> | wait <ms> | show | later (the 2-minute runnable) | quit
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <dlfcn.h>
namespace bmw {
class IDispatcher; class Bundle; class IPluginApp;
class Runnable { public: virtual ~Runnable() {} virtual void run() = 0; };
}
#ifdef LIB
namespace bmw {
template<class T> class BasicString { public: BasicString(const T*); BasicString(const BasicString&); ~BasicString(); T* d; };
template<> BasicString<char>::BasicString(const char* s) { d = (char*)malloc(strlen(s) + 1); strcpy(d, s); }
template<> BasicString<char>::~BasicString() { free(d); }
template<> BasicString<unsigned short>::BasicString(const unsigned short* s) { int n = 0; while (s[n]) ++n; d = (unsigned short*)malloc(2 * n + 2); memcpy(d, s, 2 * n + 2); }
template<> BasicString<unsigned short>::~BasicString() { free(d); }
class Parcel { public: Parcel(bool); bool readBool(bool&) const; uint32_t v[5]; };
Parcel::Parcel(bool b) { v[0] = b; }
bool Parcel::readBool(bool& b) const { b = v[0] != 0; return true; }
template<class R, class A1, class A2, class A3, class A4> struct Delegate { void* object; R (*stub)(void*, A1); };
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
class PluginApp {
public:
    PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&);
    ~PluginApp();
    bool start(); void stop(); void post(Runnable*, unsigned);
    void addHandler(unsigned, unsigned, const ActionDelegate&); void addHandler(unsigned, const ActionDelegate&);
    void updateModel(unsigned, const BasicString<unsigned short>&); void setProperty(unsigned, unsigned, const Parcel&);
};
static struct { unsigned s, e; ActionDelegate d; } H[32]; static int nh;
static struct { Runnable* r; unsigned ms; } Q[16]; static int nq, started;
static char M[4000][120]; static char V[4000];
PluginApp::PluginApp(IDispatcher&, BasicString<char> n, const Bundle&, const Bundle&) { printf("HMI app %s\n", n.d); }
PluginApp::~PluginApp() { printf("HMI deleted\n"); }
bool PluginApp::start() { started = 1; return true; }
void PluginApp::stop() { started = 0; nq = 0; }
void PluginApp::post(Runnable* r, unsigned ms) { if (nq < 16) { Q[nq].r = r; Q[nq++].ms = ms; } else printf("HMI QUEUE FULL\n"); }
void PluginApp::addHandler(unsigned s, unsigned e, const ActionDelegate& d) { H[nh].s = s; H[nh].e = e; H[nh++].d = d; }
void PluginApp::addHandler(unsigned s, const ActionDelegate& d) { H[nh].s = s; H[nh].e = 999; H[nh++].d = d; }
void PluginApp::updateModel(unsigned m, const BasicString<unsigned short>& t)
{
    char* o = M[m]; int i;
    for (i = 0; t.d[i] && o - M[m] < 115; ++i) {
        const unsigned c = t.d[i];
        if (c < 0x80) *o++ = (char)c;
        else if (c < 0x800) { *o++ = (char)(0xC0 | c >> 6); *o++ = (char)(0x80 | (c & 63)); }
        else { *o++ = (char)(0xE0 | c >> 12); *o++ = (char)(0x80 | (c >> 6 & 63)); *o++ = (char)(0x80 | (c & 63)); }
    }
    *o = 0;
}
void PluginApp::setProperty(unsigned c, unsigned p, const Parcel& v) { if (p == 3) V[c] = (char)v.v[0]; }
}
extern "C" void hmi_event(unsigned s, unsigned e, int v)
{
    bmw::Parcel p(v != 0); int i, n = 0;
    for (i = 0; i < bmw::nh; ++i) if (bmw::H[i].s == s && bmw::H[i].e == e) { bmw::H[i].d.stub(bmw::H[i].d.object, p); ++n; }
    if (!n) printf("HMI no handler for %u\n", s);
}
extern "C" void hmi_run(unsigned ms)   // what is due within ms, once each, as iDrive's own thread does
{
    int i, n = bmw::nq; bmw::Runnable* r[16]; int k = 0;
    if (!bmw::started) return;
    for (i = 0; i < n; ++i) if (bmw::Q[i].ms <= ms) r[k++] = bmw::Q[i].r; 
    for (i = 0, n = 0; i < bmw::nq; ++i) if (bmw::Q[i].ms > ms) bmw::Q[n++] = bmw::Q[i];
    bmw::nq = n;
    for (i = 0; i < k; ++i) r[i]->run();
}
extern "C" void hmi_show(unsigned label, unsigned model, int n) { for (int i = 0; i < n; ++i) if (bmw::V[label + i]) printf("| %s\n", bmw::M[model + i]); }
extern "C" void hmi_text(unsigned model, int n) { for (int i = 0; i < n; ++i) printf("| %s\n", bmw::M[model + i]); }
#else
struct Info { uint16_t major, minor; const char *name, *vendor; void* (*create)(void*, const char*, const void*, const void*); void (*destroy)(void*); };
extern "C" { void hmi_event(unsigned, unsigned, int); void hmi_run(unsigned); void hmi_show(unsigned, unsigned, int); void hmi_text(unsigned, int); }
int main(int argc, char** argv)
{
    void* l = dlopen(argv[1], RTLD_NOW), *app; int i, st = 0;
    setvbuf(stdout, 0, _IOLBF, 0);
    if (!l) { printf("HMI cannot load: %s\n", dlerror()); return 1; }
    Info* f = (Info*)dlsym(l, "pluginAppInfo");
    if (!f || f->major != 1 || strcmp(f->name, "HudMenu")) { printf("HMI bad info\n"); return 1; }
    app = f->create(&st, f->name, &st, &st);
    if (!app) { printf("HMI no app\n"); return 0; }
    for (i = 2; i < argc; ++i) {
        const char* c = argv[i]; const int v = i + 1 < argc ? atoi(argv[i + 1]) : 0;
        if (!strcmp(c, "open")) { hmi_event(v, 1, 1); st = v; ++i; }
        else if (!strcmp(c, "leave")) { hmi_event(v, 1, 0); ++i; }
        else if (!strcmp(c, "press")) { hmi_event(v, 999, 1); ++i; }
        else if (!strcmp(c, "wait")) { for (int t = 0; t < v; t += 500) { usleep(500000); hmi_run(500); } ++i; }
        else if (!strcmp(c, "later")) hmi_run(120000);
        else if (!strcmp(c, "show")) {
            printf("--- page %d\n", st);
            if (st == 311) hmi_show(3110, 3310, 10); else if (st == 312) hmi_text(3306, 1); else hmi_text(3301, 5);
        } else if (!strcmp(c, "quit")) { f->destroy(app); app = f->create(&st, f->name, &st, &st); printf("HMI %s after quit\n", app ? "app again" : "no app"); }
    }
    return 0;
}
#endif