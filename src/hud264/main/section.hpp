// section.hpp - average speed inside a speed-check section (hud264, user 2026-12-23)
//
// sections.bin (camdb/pack_sec.py, from the EVO map): each section's start and end camera, its length along the road and the road between.
// SecRun starts as the car passes the start camera on the camera's own road, adds up the metres driven (the car's
// speed over time, put right by its place on the section's road) and gives the average so far = metres driven / time since the start camera, and the metres left. It is
// over at the end camera, or when the car leaves the section's road.
//
// "SEC1", u32 count, u32 points in all, count x {i32 lat, lon of the start, i32 lat, lon of the end (1e-6 degree), u32 metres, u16 limit,
// u16 points}, then the points in order, from the start: {i32 lat, i32 lon, u32 metres from the start, u32 bulge (CamDb::Pt)}.
#ifndef HUD264_SECTION_HPP
#define HUD264_SECTION_HPP

#include "cam_limit.hpp"

class SecDb {
public:
    struct Rec { int lat0, lon0, lat1, lon1; unsigned len; unsigned short limit, points; };
    struct Pt { int lat, lon; unsigned at, bulge; };

    bool load(const char* path, const CamDb& cams) {
        recs_.clear(); pts_.clear(); first_.clear(); start_.clear(); end_.clear();
        FILE* f = fopen(path, "rb");
        if (!f) return false;
        char magic[4];
        unsigned n = 0, m = 0, sum = 0;
        bool ok = fread(magic, 1, 4, f) == 4 && !memcmp(magic, "SEC1", 4) && fread(&n, 4, 1, f) == 1 && fread(&m, 4, 1, f) == 1 &&
                  n > 0 && n <= 5000 && m > 0 && m <= 500000;
        if (ok) { recs_.resize(n); pts_.resize(m); ok = fread(&recs_[0], sizeof(Rec), n, f) == n && fread(&pts_[0], sizeof(Pt), m, f) == m; }
        fclose(f);
        for (unsigned i = 0; ok && i < n; ++i) {
            const Rec& r = recs_[i];
            first_.push_back(sum);
            sum += r.points;
            ok = r.points >= 2 && sum <= m && r.limit >= 20 && r.limit <= 130 && r.len >= 100 && r.len <= 60000;
            start_.push_back(find(cams, r.lat0, r.lon0, r.limit, 3));
            end_.push_back(find(cams, r.lat1, r.lon1, r.limit, 4));
        }
        if (!ok || sum != m) { recs_.clear(); return false; }
        return true;
    }
    size_t size() const { return recs_.size(); }
    const Rec& at(size_t i) const { return recs_[i]; }
    const Pt& pt(size_t i, unsigned k) const { return pts_[first_[i] + k]; }
    int startCam(size_t i) const { return start_[i]; }   // in the camera list, -1 = not there
    int endCam(size_t i) const { return end_[i]; }

    // where the car is on the section's road: metres from the start camera, looked for within 500 m of `about`; off = metres beside the
    // road (its curves count as on it), 1e9 = nowhere near
    double place(size_t i, const Fix& me, double about, double& off) const {
        double best = -1;
        off = 1e9;
        for (unsigned k = 1; k < recs_[i].points; ++k) {
            const Pt &a = pt(i, k - 1), &b = pt(i, k);
            if (b.at + 500.0 < about || a.at > about + 500.0) continue;
            double ae, an, be, bn;
            offsetM(me, Fix(a.lat / 1e6, a.lon / 1e6), ae, an);
            offsetM(me, Fix(b.lat / 1e6, b.lon / 1e6), be, bn);
            const double de = be - ae, dn = bn - an, l2 = de * de + dn * dn;
            double q = l2 > 0 ? -(ae * de + an * dn) / l2 : 0;
            q = q < 0 ? 0 : q > 1 ? 1 : q;
            const double e = ae + q * de, n = an + q * dn;
            double d = sqrt(e * e + n * n) - b.bulge;
            if (d < 0) d = 0;
            if (d < off) { off = d; best = a.at + q * (b.at - a.at); }
        }
        return best;
    }

private:
    static int find(const CamDb& c, int lat, int lon, unsigned limit, unsigned kind) {
        for (size_t i = c.firstFrom((lat - 3) / 1e6); i < c.size() && c.at(i).lat <= lat + 3; ++i)
            if (abs(c.at(i).lon - lon) <= 3 && c.at(i).limit == limit && c.at(i).kind == kind) return (int)i;
        return -1;
    }
    std::vector<Rec> recs_;
    std::vector<Pt> pts_;
    std::vector<unsigned> first_;
    std::vector<int> start_, end_;
};

class SecRun {
public:
    SecRun(const SecDb& db, const CamDb& cams, const CamRank& rank) : db_(db), cams_(cams), rank_(rank) { stop(NULL); have_ = false; }

    // a new position, right after CamRank::fix; the car's speed in km/h, below 0 = not known
    void fix(const Fix& me, double now, double kmh) {
        double e = 0, n = 0, dt = 0, m = 0;
        if (have_) { offsetM(last_, me, e, n); dt = now - lastT_; m = sqrt(e * e + n * n); }
        const bool jump = have_ && m > 100 + 70 * dt;
        const double v = kmh >= 0 ? kmh / 3.6 : dt > 0.3 ? m / dt : 0;
        if (cur_ >= 0) {
            if (jump) { stop("the position jumped"); }
            else {
                // The metres driven: the car's speed over time (the positions without it), put right by the place on the section's
                // road. Adding up positions alone counts every shake of them as driven.
                const SecDb::Rec& r = db_.at(cur_);
                driven_ += kmh >= 0 || dt > 3 ? v * dt : m;
                double off;
                const double place = db_.place(cur_, me, driven_, off);
                if (place >= 0 && off <= kOffM) driven_ += (place - driven_) * (dt > 3 ? 0.5 : 0.08);
                double ce, cn;                        // the last kilometre by the end camera's own road
                offsetM(Fix(r.lat1 / 1e6, r.lon1 / 1e6), me, ce, cn);
                const double d = sqrt(ce * ce + cn * cn);
                if (db_.endCam(cur_) >= 0 && d < 1000 && m >= 2) {
                    const double road = cams_.onRoad(db_.endCam(cur_), ce, cn, e / m, n / m);
                    if (road >= 0) driven_ += (r.len - road - driven_) * 0.2;
                }
                left_ = r.len > driven_ ? r.len - driven_ : 0;
                if (d < endD_) endD_ = d;
                offS_ = off > kOffM ? offS_ + dt : 0;
                if (d <= 40 || (endD_ < 150 && d > endD_ + 30)) stop("the end camera");
                else if (offS_ >= kOffS) stop("off the section's road");
                else if (driven_ > r.len * 1.15 + 300) stop("longer than the section");
                else if (now - t0_ > 3 * 3600) stop("3 hours");
            }
        }
        if (cur_ < 0 && have_ && !jump && m >= 3 && dt > 0.3 && dt < 5) begin(me, now, e / m, n / m, m / dt);
        last_ = me; lastT_ = now; have_ = true;
    }

    bool active() const { return cur_ >= 0; }          // passed the start camera
    bool shown() const { return cur_ >= 0 || armed_ >= 0; }   // or in the last metres before it
    int limit() const { return db_.at(cur_ >= 0 ? cur_ : armed_).limit; }
    double lengthM() const { return db_.at(cur_ >= 0 ? cur_ : armed_).len; }
    // metres to the end camera and the average so far, at any time between two positions
    double leftM(double now, double kmh) const {
        if (cur_ < 0) return db_.at(armed_).len;
        const double m = left_ - ahead(now, kmh);
        return m > 0 ? m : 0;
    }
    int averageKmh(double now, double kmh) const {     // 0 = not yet
        if (cur_ < 0 || now - t0_ < 2) return 0;
        return (int)((driven_ + ahead(now, kmh)) / (now - t0_) * 3.6 + 0.5);
    }
    void stop(const char* why) {
        if (why && cur_ >= 0) printf("[section] over: %s, %.0f m driven of %u in %.0f s\n", why, driven_, db_.at(cur_).len, lastT_ - t0_);
        cur_ = armed_ = -1; driven_ = left_ = t0_ = offS_ = 0; endD_ = 1e9;
    }

private:
    double ahead(double now, double kmh) const { const double dt = now - lastT_; return kmh > 0 && dt > 0 && dt < 600 ? kmh / 3.6 * dt : 0; }

    void begin(const Fix& me, double now, double he, double hn, double v) {
        armed_ = -1;
        for (size_t i = 0; i < db_.size(); ++i) {
            const SecDb::Rec& r = db_.at(i);
            if (abs(r.lat0 - (int)(me.lat * 1e6)) > 1500 || abs(r.lon0 - (int)(me.lon * 1e6)) > 1500) continue;
            double e, n;                              // the car from the start camera; the road's way there
            offsetM(Fix(r.lat0 / 1e6, r.lon0 / 1e6), me, e, n);
            const int cam = db_.startCam(i);
            if (cam >= 0 && (!cams_.facing(cam, he, hn) || (cams_.hasRoad(cam) && !rank_.wasOnRoadOf(cam)))) continue;
            const double along = e * he + n * hn, side = fabs(e * hn - n * he);
            if (side > 35 || along < -45 || along > 70) continue;
            if (along < 0) { armed_ = (int)i; continue; }
            armed_ = -1;
            cur_ = (int)i; offS_ = 0; endD_ = 1e9;
            driven_ = along; left_ = r.len - along;
            t0_ = now - along / v;                    // when the car was at the camera
            printf("[section] start: limit %d, %u m\n", r.limit, r.len);
            return;
        }
    }

    static const int kOffM = 70, kOffS = 8;
    const SecDb& db_;
    const CamDb& cams_;
    const CamRank& rank_;
    int cur_, armed_;
    double driven_, left_, t0_, offS_, lastT_, endD_;
    Fix last_;
    bool have_;
};

// inside a section: the phone's next step takes the HUD when it is this near (a section can be many kilometres long)
// Not for a mere change of the road's name (2) or straight on (36): cameras come before the guidance (user 2026-12-23; the car's own
// warnings and music come before both, the cluster sees to that).
inline bool stepFirst(int type, double stepM, int limit) { return type != 36 && type != 2 && stepM >= 0 && stepM <= (limit >= CamRank::kFastKmh ? 1000 : 300); }

#endif
