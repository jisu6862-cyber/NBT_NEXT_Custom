// nbt_hudmenu.cpp - does the work of iDrive's page "HUD" (user 2027-01-01), started by the page; texts for it in RAM/nbt-hudmenu.
//   update           the camera file (FineVu: speedcam.zip or the unpacked speedcam_k.bin) from a USB stick becomes the HUD's own list:
//                    cameras.bin + sections.bin, each replaced in one step
//   cluster 6wa|6wb  which instrument cluster the guidance is drawn for
//   sample           the HUD program running, so that a choice can be seen
// cam-base.bin (made on the PC, make_base.py) knows the roads that lead to the cameras and the roads of the sections: FineVu gives only
// three points a camera. A camera that is in it (same place, same direction) gets that road, a new one FineVu's three points; a section
// whose road is not known is shown by its two cameras, without an average.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "section.hpp"

typedef std::vector<unsigned char> Bytes;
static std::string root() { const char* r = getenv("HUDMENU_ROOT"); return r ? r : ""; }   // the tests' pretend car
static std::string pkg(const char* n) { return root() + "/var/opt/hmi/data/rw/NbtAndroidAutoRT/" + n; }
static std::string ram(const char* n) { return root() + "/fs/ram3/" + n; }
static bool exists(const std::string& p) { return access(p.c_str(), F_OK) == 0; }
static bool touch(const std::string& p) { const int fd = open(p.c_str(), O_WRONLY | O_CREAT, 0644); if (fd < 0) return false; close(fd); return true; }
static void gone(const std::string& p) { if (exists(p)) unlink(p.c_str()); }

// what the page shows; written whole, so the page never reads half of it
static std::string g_page;
static void say(const char* f, ...) {
    char b[400];
    va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v);
    g_page += b; g_page += "\n";
    printf("%s\n", b); fflush(stdout);
    const std::string p = ram("nbt-hudmenu/update.txt"), t = p + ".tmp";
    FILE* o = fopen(t.c_str(), "w");
    if (o) { fputs(g_page.c_str(), o); fclose(o); rename(t.c_str(), p.c_str()); }
}
static std::string comma(unsigned n) { char b[24]; if (n < 1000) snprintf(b, sizeof b, "%u", n); else snprintf(b, sizeof b, "%u,%03u", n / 1000, n % 1000); return b; }
static int failed(const char* why, const char* what) { say("%s", why); if (what) say("%s", what); say("차에 있던 자료는 그대로예요"); return 1; }

static bool readAll(const std::string& p, Bytes& b, size_t most) {
    struct stat s;
    if (stat(p.c_str(), &s) != 0 || !S_ISREG(s.st_mode) || s.st_size <= 0 || (size_t)s.st_size > most) return false;
    b.resize(s.st_size);
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return false;
    const bool ok = fread(&b[0], 1, b.size(), f) == b.size();
    fclose(f);
    return ok;
}
static bool writeAll(const std::string& p, const Bytes& b) {
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(&b[0], 1, b.size(), f) == b.size() && fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (fclose(f) != 0) ok = false;
    if (!ok) unlink(p.c_str());
    return ok;
}
template<class T> static void put(Bytes& b, const T& v) { const unsigned char* p = (const unsigned char*)&v; b.insert(b.end(), p, p + sizeof v); }
static unsigned le(const Bytes& b, size_t at, int n) { unsigned v = 0; for (int i = 0; i < n; ++i) v |= (unsigned)b[at + i] << 8 * i; return v; }

// ---- zip: one file out of it ----
static unsigned crc32(const Bytes& b) {
    static unsigned t[256];
    if (!t[1]) for (unsigned i = 0; i < 256; ++i) { unsigned c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1; t[i] = c; }
    unsigned c = 0xFFFFFFFFu;
    for (size_t i = 0; i < b.size(); ++i) c = t[(c ^ b[i]) & 255] ^ c >> 8;
    return ~c;
}
class Inflate {                                       // RFC 1951
public:
    Inflate(const unsigned char* p, size_t n, Bytes& out, size_t size) : p_(p), n_(n), at_(0), bits_(0), have_(0), bad_(false), out_(out), size_(size) {}
    bool run() {
        out_.clear(); out_.reserve(size_);
        for (int last = 0; !last && !bad_;) {
            last = get(1);
            const int type = get(2);
            if (type == 0) stored();
            else if (type == 1 || type == 2) {
                Code l, d;
                if (type == 1) fixed(l, d); else dynamic(l, d);
                if (!bad_) codes(l, d);
            } else bad_ = true;
        }
        return !bad_ && out_.size() == size_;
    }
private:
    struct Code { unsigned short count[16], symbol[288]; };
    int get(int n) {
        while (have_ < n) { if (at_ >= n_) { bad_ = true; return 0; } bits_ |= (unsigned)p_[at_++] << have_; have_ += 8; }
        const int v = bits_ & ((1u << n) - 1);
        bits_ >>= n; have_ -= n;
        return v;
    }
    void stored() {
        bits_ = 0; have_ = 0;
        if (at_ + 4 > n_) { bad_ = true; return; }
        const unsigned len = p_[at_] | p_[at_ + 1] << 8, no = p_[at_ + 2] | p_[at_ + 3] << 8;
        at_ += 4;
        if ((len ^ no) != 0xFFFF || at_ + len > n_ || out_.size() + len > size_) { bad_ = true; return; }
        out_.insert(out_.end(), p_ + at_, p_ + at_ + len);
        at_ += len;
    }
    void build(Code& c, const unsigned char* len, int n) {
        unsigned short at[16];
        int left = 1;
        memset(&c, 0, sizeof c);
        for (int i = 0; i < n; ++i) ++c.count[len[i]];
        for (int i = 1; i < 16; ++i) { left = left * 2 - c.count[i]; if (left < 0) { bad_ = true; return; } }
        at[1] = 0;
        for (int i = 1; i < 15; ++i) at[i + 1] = at[i] + c.count[i];
        for (int i = 0; i < n; ++i) if (len[i]) c.symbol[at[len[i]]++] = (unsigned short)i;
    }
    int decode(const Code& c) {
        int code = 0, first = 0, index = 0;
        for (int i = 1; i < 16 && !bad_; ++i) {
            code |= get(1);
            const int n = c.count[i];
            if (code - n < first) return c.symbol[index + code - first];
            index += n; first = (first + n) << 1; code <<= 1;
        }
        bad_ = true;
        return 0;
    }
    void fixed(Code& l, Code& d) {
        unsigned char n[288];
        for (int i = 0; i < 288; ++i) n[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        build(l, n, 288);
        memset(n, 5, 30);
        build(d, n, 30);
    }
    void dynamic(Code& l, Code& d) {
        static const unsigned char order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        unsigned char n[320];
        const int nl = get(5) + 257, nd = get(5) + 1, nc = get(4) + 4;
        if (nl > 286 || nd > 30) { bad_ = true; return; }
        memset(n, 0, sizeof n);
        for (int i = 0; i < nc; ++i) n[order[i]] = (unsigned char)get(3);
        build(l, n, 19);
        int i = 0;
        memset(n + 19, 0, sizeof n - 19);
        unsigned char m[320]; memset(m, 0, sizeof m);
        while (i < nl + nd && !bad_) {
            const int s = decode(l);
            if (s < 16) { m[i++] = (unsigned char)s; continue; }
            int v = 0, k;
            if (s == 16) { if (!i) { bad_ = true; return; } v = m[i - 1]; k = 3 + get(2); }
            else k = s == 17 ? 3 + get(3) : 11 + get(7);
            if (i + k > nl + nd) { bad_ = true; return; }
            while (k--) m[i++] = (unsigned char)v;
        }
        if (bad_ || !m[256]) { bad_ = true; return; }
        build(l, m, nl);
        build(d, m + nl, nd);
    }
    void codes(const Code& l, const Code& d) {
        static const unsigned short lb[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const unsigned char le_[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static const unsigned short db[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        static const unsigned char de[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        while (!bad_) {
            int s = decode(l);
            if (bad_ || s == 256) return;
            if (s < 256) { if (out_.size() >= size_) { bad_ = true; return; } out_.push_back((unsigned char)s); continue; }
            s -= 257;
            if (s >= 29) { bad_ = true; return; }
            int n = lb[s] + get(le_[s]);
            const int q = decode(d);
            if (q >= 30) { bad_ = true; return; }
            const size_t back = db[q] + get(de[q]);
            if (bad_ || back > out_.size() || out_.size() + n > size_) { bad_ = true; return; }
            while (n--) out_.push_back(out_[out_.size() - back]);
        }
    }
    const unsigned char* p_; size_t n_, at_; unsigned bits_; int have_; bool bad_; Bytes& out_; size_t size_;
};
static bool named(const std::string& path, const char* want) {
    const size_t s = path.find_last_of("/\\");
    return strcasecmp(path.c_str() + (s == std::string::npos ? 0 : s + 1), want) == 0;
}
static bool fromZip(const Bytes& z, const char* want, Bytes& out) {
    if (z.size() < 22) return false;
    size_t e = z.size() - 22;
    while (le(z, e, 4) != 0x06054b50) { if (!e || z.size() - e > 66000) return false; --e; }
    const unsigned n = le(z, e + 10, 2);
    size_t at = le(z, e + 16, 4);
    for (unsigned i = 0; i < n && at + 46 <= z.size() && le(z, at, 4) == 0x02014b50; ++i) {
        const unsigned how = le(z, at + 10, 2), crc = le(z, at + 16, 4), packed = le(z, at + 20, 4), size = le(z, at + 24, 4);
        const unsigned nl = le(z, at + 28, 2), skip = nl + le(z, at + 30, 2) + le(z, at + 32, 2), local = le(z, at + 42, 4);
        if (at + 46 + nl > z.size()) return false;
        const std::string name((const char*)&z[at + 46], nl);
        if (named(name, want)) {
            if (size == 0 || size > 40u << 20 || local > z.size() - 30 || le(z, local, 4) != 0x04034b50 || (le(z, at + 8, 2) & 1)) return false;
            const size_t data = (size_t)local + 30 + le(z, local + 26, 2) + le(z, local + 28, 2);
            if (data > z.size() || packed > z.size() - data) return false;
            if (how == 0) { if (packed != size) return false; out.assign(z.begin() + data, z.begin() + data + packed); }
            else if (how == 8) { if (!Inflate(&z[data], packed, out, size).run()) return false; }
            else return false;
            return crc32(out) == crc;
        }
        at += 46 + skip;
    }
    return false;
}

// ---- the stick ----
// speedcam*.zip or speedcam_k.bin, in the stick's top folder or one below; the newest of several
static void look(const std::string& dir, int deep, std::string& best, time_t& when, bool& other) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    while (struct dirent* e = readdir(d)) {
        const std::string n = e->d_name, p = dir + "/" + n;
        if (n[0] == '.' ) continue;
        struct stat s;
        if (stat(p.c_str(), &s) != 0) continue;
        if (S_ISDIR(s.st_mode)) { if (deep) look(p, deep - 1, best, when, other); continue; }
        other = true;
        const size_t l = n.size();
        const bool zip = l > 4 && !strcasecmp(n.c_str() + l - 4, ".zip") && !strncasecmp(n.c_str(), "speedcam", 8);
        if (!zip && strcasecmp(n.c_str(), "speedcam_k.bin")) continue;
        if (best.empty() || s.st_mtime > when) { best = p; when = s.st_mtime; }
    }
    closedir(d);
}
static std::string onStick(bool& stick, bool& files) {
    std::string best; time_t when = 0;
    stick = files = false;
    DIR* d = opendir((root() + "/fs").c_str());
    if (!d) return best;
    while (struct dirent* e = readdir(d)) if (!strncmp(e->d_name, "usb", 3)) { stick = true; look(root() + "/fs/" + e->d_name, 1, best, when, files); }
    closedir(d);
    return best;
}

// ---- the lists ----
struct Raw { int lat[3], lon[3]; unsigned short head[3]; unsigned char limit; char letter; };
struct Way { short e, n; unsigned short road, bulge; };
struct BaseCam { int lat7, lon7; unsigned short head; char letter; unsigned char limit; int lat, lon; unsigned short h, points; };
struct BaseSec { unsigned a, b; SecDb::Rec rec; };
typedef char Sizes[sizeof(BaseCam) == 24 && sizeof(BaseSec) == 32 && sizeof(Way) == 8 && sizeof(SecDb::Pt) == 16 ? 1 : -1];
struct Base {
    std::vector<BaseCam> cam; std::vector<unsigned> first; std::vector<Way> way; std::vector<BaseSec> sec; std::vector<SecDb::Pt> pts;
    std::vector<unsigned> byLat;
    bool load(const std::string& p) {
        Bytes b;
        if (!readAll(p, b, 40u << 20) || b.size() < 20 || memcmp(&b[0], "FVB1", 4)) return false;
        const size_t n = le(b, 4, 4), w = le(b, 8, 4), s = le(b, 12, 4), q = le(b, 16, 4);
        if (n > 200000 || w > 2000000 || s > 5000 || q > 500000 || b.size() < 20 + n * 24 + w * 8 + s * 32 + q * 16 || !n || !w || !s || !q) return false;
        const unsigned char* at = &b[20];
        cam.resize(n); memcpy(&cam[0], at, n * 24); at += n * 24;
        way.resize(w); memcpy(&way[0], at, w * 8); at += w * 8;
        sec.resize(s); memcpy(&sec[0], at, s * 32); at += s * 32;
        pts.resize(q); memcpy(&pts[0], at, q * 16);
        size_t k = 0;
        for (size_t i = 0; i < n; ++i) { first.push_back(k); k += cam[i].points; byLat.push_back(i); }
        if (k != w) return false;
        k = 0;
        for (size_t i = 0; i < s; ++i) { if (sec[i].a >= n || sec[i].b >= n) return false; k += sec[i].rec.points; }
        if (k != q) return false;
        std::stable_sort(byLat.begin(), byLat.end(), Less(cam));
        return true;
    }
    struct Less { const std::vector<BaseCam>& c; explicit Less(const std::vector<BaseCam>& x) : c(x) {} bool operator()(unsigned a, unsigned b) const { return c[a].lat7 < c[b].lat7; } };
    // the same camera: the very same place first, else the nearest within 15 m that looks the same way; -1 = a new one
    int find(const Raw& r) const {
        if (cam.empty()) return -1;
        const double k = cos(r.lat[0] * 1.7453292519943295e-9);
        int best = -1;
        double off = 15;
        size_t a = 0, b = byLat.size();
        while (a < b) { const size_t m = (a + b) / 2; if (cam[byLat[m]].lat7 < r.lat[0] - 1400) a = m + 1; else b = m; }
        for (; a < byLat.size() && cam[byLat[a]].lat7 <= r.lat[0] + 1400; ++a) {
            const BaseCam& c = cam[byLat[a]];
            const bool end = c.letter == 'A' || c.letter == 'B' || r.letter == 'A' || r.letter == 'B';
            const int turn = abs((c.head - r.head[0] + 540) % 360 - 180);
            if ((end && c.letter != r.letter) || turn > 20) continue;
            const double d = hypot((c.lat7 - r.lat[0]) * .011132, (c.lon7 - r.lon[0]) * .011132 * k) + turn * .01 + (c.letter != r.letter) * .005 + (c.limit != r.limit) * .002;
            if (d < off) { off = d; best = (int)byLat[a]; }
        }
        return best;
    }
};
// a new camera's road: FineVu's own three points
static void ownWay(const Raw& r, std::vector<Way>& w) {
    const double la = r.lat[0] / 1e7, lo = r.lon[0] / 1e7, k = cos(la * 0.017453292519943295);
    double x0 = 0, y0 = 0, m = 0;
    for (int j = 1; j < 3; ++j) {
        const double x = (r.lon[j] / 1e7 - lo) * 111320 * k, y = (r.lat[j] / 1e7 - la) * 111320, l = hypot(x - x0, y - y0);
        const double turn = abs((r.head[j] - r.head[j - 1] + 540) % 360 - 180);
        double g = 10 + l / 2 * tan(turn / 4 * 0.017453292519943295);
        if (g > 60) g = 60;
        m += l;
        if (fabs(x) > 32000 || fabs(y) > 32000 || m > 65000) return;
        Way v = {(short)nearbyint(x), (short)nearbyint(y), (unsigned short)nearbyint(m), (unsigned short)nearbyint(g)};
        w.push_back(v);
        x0 = x; y0 = y;
    }
}
struct Key { int lat, lon, limit, kind, head;
    bool operator<(const Key& o) const { return lat != o.lat ? lat < o.lat : lon != o.lon ? lon < o.lon : limit != o.limit ? limit < o.limit : kind != o.kind ? kind < o.kind : head < o.head; } };
struct ByStart { bool operator()(const std::pair<SecDb::Rec, unsigned>& a, const std::pair<SecDb::Rec, unsigned>& b) const {
    return a.first.lat0 != b.first.lat0 ? a.first.lat0 < b.first.lat0 : a.first.lon0 < b.first.lon0; } };
struct Made { Bytes cams, secs; unsigned date, all, sections, fresh, plain, left; };

static bool build(const Bytes& d, const Base& base, Made& o) {
    if (d.size() < 36 || memcmp(&d[0], "FINE", 4)) { printf("not a FineVu list\n"); return false; }
    o.date = le(d, 4, 4);                             // 20270101
    const unsigned n = le(d, 8, 4);
    if (n < 5000 || n > 200000 || d.size() < 36 + (size_t)n * 32) { printf("%u cameras in %u bytes\n", n, (unsigned)d.size()); return false; }
    std::map<Key, std::vector<Way> > R;
    std::vector<int> in(n, -1), lim(n, 0);
    std::vector<char> letter(n, 0);
    std::vector<std::vector<unsigned> > now(base.cam.size());
    unsigned bad = 0;
    o.fresh = o.left = 0;
    for (unsigned i = 0; i < n; ++i) {
        const size_t q = 36 + 32 * (size_t)i;
        Raw r;
        r.letter = (char)d[q]; r.limit = d[q + 1];
        bool ok = r.letter == 'S' || r.letter == 'T' || r.letter == 'A' || r.letter == 'B';
        for (int k = 0; k < 3; ++k) {
            r.lat[k] = (int)le(d, q + 2 + 10 * k, 4); r.lon[k] = (int)le(d, q + 6 + 10 * k, 4); r.head[k] = (unsigned short)(le(d, q + 10 + 10 * k, 2) % 360);
            if (r.lat[k] < 320000000 || r.lat[k] > 400000000 || r.lon[k] < 1230000000 || r.lon[k] > 1330000000) ok = false;
        }
        if (!ok) { ++bad; continue; }
        letter[i] = r.letter; lim[i] = r.limit;
        const int b = base.find(r);
        in[i] = b;
        if (b >= 0) now[b].push_back(i);
        if (r.limit < 20 || r.limit > 130) { ++o.left; continue; }
        Key k;
        k.limit = r.limit; k.kind = r.letter == 'S' ? 2 : r.letter == 'T' ? 1 : r.letter == 'A' ? 3 : 4;
        std::vector<Way> w;
        if (b >= 0) {
            const BaseCam& c = base.cam[b];
            k.lat = c.lat; k.lon = c.lon; k.head = c.h;
            w.assign(base.way.begin() + base.first[b], base.way.begin() + base.first[b] + c.points);
        } else {
            volatile double la = r.lat[0] / 1e7, lo = r.lon[0] / 1e7; la = la * 1e6; lo = lo * 1e6;
            k.lat = (int)nearbyint(la); k.lon = (int)nearbyint(lo); k.head = r.head[0];
            ownWay(r, w);
            ++o.fresh;
        }
        std::map<Key, std::vector<Way> >::iterator f = R.find(k);
        if (f == R.end()) R[k] = w; else if (f->second.size() < w.size()) f->second = w;
    }
    if (bad * 50 > n || R.size() < 5000) { printf("%u of %u records are not cameras\n", bad, n); return false; }
    o.cams.clear();
    o.cams.insert(o.cams.end(), "CAM3", "CAM3" + 4);
    put(o.cams, (unsigned)R.size());
    unsigned points = 0;
    for (std::map<Key, std::vector<Way> >::iterator i = R.begin(); i != R.end(); ++i) {
        put(o.cams, i->first.lat); put(o.cams, i->first.lon); put(o.cams, (unsigned short)i->first.limit); put(o.cams, (unsigned char)i->first.kind);
        put(o.cams, (unsigned char)0); put(o.cams, (unsigned short)i->first.head); put(o.cams, (unsigned short)i->second.size());
        points += i->second.size();
    }
    put(o.cams, points);
    for (std::map<Key, std::vector<Way> >::iterator i = R.begin(); i != R.end(); ++i)
        for (size_t k = 0; k < i->second.size(); ++k) put(o.cams, i->second[k]);
    o.all = R.size();
    // the sections: both ends still there, with one limit
    std::vector<std::pair<SecDb::Rec, unsigned> > S;
    std::vector<char> used(n, 0);
    unsigned at2 = 0, pts = 0;
    for (size_t s = 0; s < base.sec.size(); ++s) {
        const BaseSec& b = base.sec[s];
        const unsigned from = at2;
        at2 += b.rec.points;
        bool done = false;
        for (size_t i = 0; i < now[b.a].size() && !done; ++i) for (size_t j = 0; j < now[b.b].size() && !done; ++j) {
            const unsigned x = now[b.a][i], y = now[b.b][j];
            if (letter[x] != 'A' || letter[y] != 'B' || lim[x] != lim[y] || lim[x] < 20 || lim[x] > 130) continue;
            SecDb::Rec r = b.rec;
            r.limit = (unsigned short)lim[x];
            S.push_back(std::make_pair(r, from));
            pts += r.points;
            used[x] = 1; done = true;
        }
    }
    std::stable_sort(S.begin(), S.end(), ByStart());
    o.secs.clear();
    o.secs.insert(o.secs.end(), "SEC1", "SEC1" + 4);
    put(o.secs, (unsigned)S.size()); put(o.secs, pts);
    for (size_t i = 0; i < S.size(); ++i) put(o.secs, S[i].first);
    for (size_t i = 0; i < S.size(); ++i) for (unsigned k = 0; k < S[i].first.points; ++k) put(o.secs, base.pts[S[i].second + k]);
    o.sections = S.size();
    o.plain = 0;
    for (unsigned i = 0; i < n; ++i) if (letter[i] == 'A' && !used[i]) ++o.plain;
    return true;
}

static void flush() { if (system("sync") != 0) printf("sync: not 0\n"); }
static bool running() { return system(("sh " + ram("hud264/hud264-ctl.sh") + " status 2>/dev/null | grep '^hud264 running' >/dev/null").c_str()) == 0; }
static void ctl(const char* what) { const std::string c = ram("hud264/hud264-ctl.sh"); if (exists(c)) { if (system(("sh " + c + " " + what + " </dev/null >/dev/null 2>&1").c_str()) != 0) printf("ctl %s: not 0\n", what); } }

static int update(const std::string& base) {
    const std::string dir = pkg("hud264/"), cam = dir + "cameras.bin", sec = dir + "sections.bin";
    say("USB에서 파일을 찾고 있어요");
    bool stick, files;
    const std::string from = onStick(stick, files);
    if (from.empty())
        return !files ? failed("USB를 찾지 못했어요", "꽂고 10초 뒤에 눌러 주세요")
                      : failed("speedcam.zip이 없어요", "USB 맨 위에 넣어 주세요");
    say("찾았어요: %s", from.substr(from.rfind('/') + 1).c_str());
    Bytes raw, d;
    if (!readAll(from, raw, 64u << 20)) return failed("파일을 읽지 못했어요", "USB를 다시 꽂고 눌러 주세요");
    if (named(from, "speedcam_k.bin")) d.swap(raw);
    else if (!fromZip(raw, "speedcam_k.bin", d)) return failed("파일이 깨졌거나 다른 파일이에요", "파일을 다시 받아 주세요");
    say("HUD용으로 바꾸고 있어요");
    Base b;
    if (!b.load(base)) printf("no base list: every camera with FineVu's own points\n");
    Made m;
    if (!build(d, b, m)) return failed("과속카메라 자료가 아니에요", "speedcam.zip인지 확인해 주세요");
    say("저장하고 있어요");
    const std::string cn = cam + ".new", sn = sec + ".new";
    CamDb cams; SecDb secs;
    gone(cn); gone(sn);                               // left by a cut before
    const bool wrote = writeAll(cn, m.cams) && writeAll(sn, m.secs);
    const bool ok = wrote && cams.load(cn.c_str()) && cams.size() == m.all && (!m.sections || secs.load(sn.c_str(), cams));
    if (!ok) { gone(cn); gone(sn); return failed("저장하지 못했어요", wrote ? 0 : "차의 저장 공간이 모자랄 수 있어요"); }
    const bool was = running();
    // each new list goes over the old one in one step: a power cut leaves a whole list, never none
    if (rename(cn.c_str(), cam.c_str()) != 0 || rename(sn.c_str(), sec.c_str()) != 0) { gone(cn); gone(sn); return failed("저장하지 못했어요", 0); }
    if (FILE* f = fopen((dir + "cam-info.txt").c_str(), "w")) {
        fprintf(f, "date=%u\ncameras=%u\nsections=%u\n", m.date, m.all, m.sections);
        fflush(f); fsync(fileno(f)); fclose(f);
    }
    flush();
    if (was) { say("HUD에 적용하고 있어요"); ctl("stop"); ctl("start"); }
    g_page.clear();
    say("업데이트가 끝났어요");
    say("자료 날짜: %u년 %u월 %u일", m.date / 10000, m.date / 100 % 100, m.date % 100);
    say("과속카메라 %s곳", comma(m.all).c_str());
    say("평균속도 구간 %u곳", m.sections);
    if (m.fresh) say("새로 생긴 카메라 %s곳", comma(m.fresh).c_str());
    say("%s", was ? "HUD에 바로 적용됐어요" : "다음에 폰을 연결하면 적용돼요");
    say("이제 USB를 빼도 돼요");
    printf("left out %u, sections without an average %u\n", m.left, m.plain);
    return 0;
}

// 6wa: hud264 draws (cluster-off keeps nbt_cluster away). 6wb: nbt_cluster draws and hud264 gives it the cameras (hud-6wb,
// hud264-ctl.sh). On a car whose slot starts nbt_cluster itself (our installer's 6WB) that one goes first.
static int cluster(const char* which) {
    const bool b = !strcmp(which, "6wb");
    if (!b && strcmp(which, "6wa")) return 2;
    if (b && !exists(pkg("hud264/nbt_cluster-6wb"))) { printf("no nbt_cluster-6wb\n"); return 1; }
    const bool was = running();
    ctl("stop");
    if (!exists(pkg("cluster-off"))) { touch(pkg("cluster-off")); if (system("slay nbt_cluster >/dev/null 2>&1") != 0) printf("no nbt_cluster ran\n"); }
    if (b) touch(pkg("hud-6wb")); else gone(pkg("hud-6wb"));
    flush();
    if (was) ctl("start");
    printf("cluster %s, %s\n", which, was ? "running again" : "for the next start");
    return 0;
}

int main(int argc, char** argv) {
    setvbuf(stdout, 0, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN);
    mkdir(ram("nbt-hudmenu").c_str(), 0755);
    const char* what = argc > 1 ? argv[1] : "";
    if (!strcmp(what, "sample")) { if (!running()) ctl("start"); return 0; }
    // one at a time; a lock whose program is gone counts for nothing
    const std::string lock = ram("nbt-hudmenu/lock");
    int old = 0;
    if (FILE* f = fopen(lock.c_str(), "r")) { if (fscanf(f, "%d", &old) != 1) old = 0; fclose(f); }
    if (old > 1 && kill(old, 0) == 0) { printf("busy\n"); return 3; }
    if (FILE* f = fopen(lock.c_str(), "w")) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }
    std::string base(argv[0]);
    base = base.find('/') == std::string::npos ? "cam-base.bin" : base.substr(0, base.rfind('/') + 1) + "cam-base.bin";
    if (getenv("HUDMENU_BASE")) base = getenv("HUDMENU_BASE");
    int r = 2;
    if (!strcmp(what, "update")) r = update(base);
    else if (!strcmp(what, "cluster") && argc > 2) r = cluster(argv[2]);
    else printf("usage: nbt_hudmenu update | cluster 6wa|6wb | sample\n");
    gone(lock);
    return r;
}