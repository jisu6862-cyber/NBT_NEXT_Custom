// cam_limit.hpp - the speed limit of the camera the phone announces (hud264, user 2026-12-10)
//
// The phone gives a camera's distance but no limit. The police list (data.go.kr 15028200, fixed cameras only) gives place and
// limit. While a camera is announced, the list's cameras that fit the car's position, its course and the announced distance
// are kept; the limit is known once all that are left have the same one. No match or different limits: no limit shown.
//
// The list has no usable direction (1/2/3 = up/down/both along the road), so the other carriageway's camera can fit as well:
// harmless with the same limit, no limit shown with another.
//
// Position: read-only from the Korean navigation's send ring (APN_Shm_MostTelSend, qnx-xgcc/src/shmtail.c), CD/01 fkt 202 op C,
// to 3002,
// once a second, sent with and without Android Auto: longitude, latitude as u32 big-endian, 1/3600000 degree + 2^31 (checked
// 2026-12-10 against fkt 20B: 2-23 m apart at 100 km/h).
#ifndef HUD264_CAM_LIMIT_HPP
#define HUD264_CAM_LIMIT_HPP

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <string>
#include <vector>
#include "car_pos.h"   // a copy of valinet-build's (build-evo.ps1 brings it)

struct Fix {
    double lat, lon;
    Fix() : lat(0), lon(0) {}
    Fix(double a, double o) : lat(a), lon(o) {}
};

// metres east and north of a (good for a few km)
inline void offsetM(const Fix& a, const Fix& b, double& e, double& n) {
    n = (b.lat - a.lat) * 111320.0;
    e = (b.lon - a.lon) * 111320.0 * cos(a.lat * 0.017453292519943295);
}

// "CAM1", u32 count, then count x {i32 lat, i32 lon in 1e-6 degree, u32 limit km/h}, little-endian, sorted by lat;
// "CAM2" (camdb/pack.py, 2026-12-11): the same 12 bytes with {u16 limit, u8 kind, u8 zone} in place of the u32 limit, so
// a CAM1 file reads as kind 0, zone 0.
// "CAM3" (camdb/pack_evo.py, 2026-12-23): 16 bytes, the CAM2 ones and {u16 heading, u16 points}: the direction of travel the
// camera watches (degrees clockwise from north, 0xFFFF = not known), from the EVO map, and how many points of the road that
// leads to it follow the cameras: u32 number of points, then per camera in the same order, going back from the camera,
// {i16 metres east, i16 metres north of the camera, u16 metres of road to the camera, u16 bulge}: how far the road's curve may
// stand from the straight line to the point before. A camera with a road counts only for a car on that road.
class CamDb {
public:
    struct Rec { int lat, lon; unsigned short limit; unsigned char kind, zone; unsigned short heading, points; };
    struct Pt { short e, n; unsigned short road, bulge; };   // pack.py, pack_evo.py
    CamDb() : dirs_(false) {}

    bool load(const char* path) {
        recs_.clear(); pts_.clear(); first_.clear();
        dirs_ = false;
        FILE* f = fopen(path, "rb");
        if (!f) return false;
        char magic[4];
        unsigned n = 0;
        bool ok = fread(magic, 1, 4, f) == 4 && (!memcmp(magic, "CAM1", 4) || !memcmp(magic, "CAM2", 4) || !memcmp(magic, "CAM3", 4)) &&
                  fread(&n, 4, 1, f) == 1 && n > 0 && n <= 200000;
        if (ok) {
            recs_.resize(n);
            const bool three = magic[3] == '3';
            for (unsigned i = 0; ok && i < n; ++i) {
                recs_[i].heading = 0xFFFF; recs_[i].points = 0;
                ok = fread(&recs_[i], three ? 16 : 12, 1, f) == 1 && (recs_[i].heading < 360 || recs_[i].heading == 0xFFFF);
            }
            dirs_ = three;
            unsigned m = 0;
            if (ok && three) {
                first_.resize(n);
                for (unsigned i = 0; i < n; ++i) { first_[i] = m; m += recs_[i].points; }
                unsigned have = 0;
                ok = fread(&have, 4, 1, f) == 1 && have == m && m <= 2000000;
                if (ok && m) { pts_.resize(m); ok = fread(&pts_[0], sizeof(Pt), m, f) == m; }
            }
            for (unsigned i = 0; ok && i < n; ++i)
                ok = recs_[i].limit >= 20 && recs_[i].limit <= 130 && (!i || recs_[i - 1].lat <= recs_[i].lat);
        }
        fclose(f);
        if (!ok) { recs_.clear(); pts_.clear(); first_.clear(); dirs_ = false; }
        return ok;
    }
    bool directions() const { return dirs_; }
    bool hasRoad(size_t i) const { return recs_[i].points > 0; }
    // is the car (e, n metres from the camera, going he, hn) on the road that leads to camera i? the metres of road left, -1 = no
    double onRoad(size_t i, double e, double n, double he, double hn) const {
        double be = 0, bn = 0, br = 0, best = -1, off = 1e9;          // the point before, nearer to the camera
        for (unsigned k = 0; k < recs_[i].points; ++k) {
            const Pt& p = pts_[first_[i] + k];
            const double de = be - p.e, dn = bn - p.n, l2 = de * de + dn * dn;   // the way the traffic goes
            if (l2 > 0) {
                double q = ((e - p.e) * de + (n - p.n) * dn) / l2;
                if (q >= 0 && q <= 1) {                                // beside this piece
                    const double se = e - p.e - q * de, sn = n - p.n - q * dn, s = sqrt(se * se + sn * sn), l = sqrt(l2);
                    const double c = (he * de + hn * dn) / l;
                    if (s <= kLaneM + p.bulge && c >= (p.bulge > 20 ? 0.5 : 0.8) && s < off) { off = s; best = p.road - q * (p.road - br); }
                } else {                                               // in the gap outside a bend
                    const double se = e - p.e, sn = n - p.n, s = sqrt(se * se + sn * sn);
                    if (s <= kLaneM && s < off && (he * de + hn * dn) / sqrt(l2) >= 0.5) { off = s; best = p.road; }
                }
            }
            be = p.e; bn = p.n; br = p.road;
        }
        return best;
    }
    // does camera i watch cars that drive this way (unit vector east, north)? within 60 degrees; not known = yes
    bool facing(size_t i, double he, double hn) const {
        const unsigned h = recs_[i].heading;
        if (h == 0xFFFF) return true;
        return cos(h * 0.017453292519943295 - atan2(he, hn)) >= 0.5;    // one cos: the car's libm has no sincos
    }
    size_t size() const { return recs_.size(); }
    const Rec& at(size_t i) const { return recs_[i]; }

    // what the HUD's text line says of camera i (short: Hangul is wide on the HUD; no comma or dot, they blank a text)
    std::string kindText(size_t i) const {
        const Rec& r = recs_[i];
        std::string t = r.zone == 2 ? "스쿨존 " : r.zone == 1 ? "노인보호 " : "";
        switch (r.kind) {
            case 1: return t + "과속단속";
            case 2: return t + "신호과속";
            case 3: return t + "구간단속 시작";
            case 4: return t + "구간단속 끝";
            case 6: return t + "이동식단속";
            default: return t + "단속카메라";
        }
    }
    Fix pos(size_t i) const { return Fix(recs_[i].lat / 1e6, recs_[i].lon / 1e6); }

    size_t firstFrom(double lat) const {
        size_t a = 0, b = recs_.size();
        const double v = lat * 1e6;
        while (a < b) {
            const size_t m = (a + b) / 2;
            if (recs_[m].lat < v) a = m + 1; else b = m;
        }
        return a;
    }

private:
    static const int kLaneM = 28;            // a wide road's outer lane, the GPS (about 8 m) and the map together
    std::vector<Rec> recs_;
    std::vector<Pt> pts_;
    std::vector<unsigned> first_;            // each camera's first point
    bool dirs_;
};

class CamLimit {
public:
    explicit CamLimit(const CamDb& db) : db_(db), best_(-1) { reset(); }

    void reset() { track_.clear(); endCamera(); }

    // a new position, once a second
    void fix(const Fix& p, double now) {
        if (!track_.empty()) {
            double e, n;
            offsetM(track_.back().p, p, e, n);
            const double dt = now - track_.back().t;
            if (dt > 8 || e * e + n * n > (100 + 70 * dt) * (100 + 70 * dt)) reset();      // a gap or a jump
        }
        Pt q; q.p = p; q.t = now;
        track_.push_back(q);
        if (track_.size() > 12) track_.erase(track_.begin());
    }

    // the announced distance at any time: a jump up is the next camera
    void announced(double distM) {
        if (distM < 0 || (have_ && distM > lastD_ + 80)) endCamera();
    }

    // right after fix() while a camera is announced: its distance and the car's speed (m/s)
    // (2026-12-11: a rule dropping limits far below the car's speed was tried and rolled back at the user's request.)
    void camera(double distM, double v) {
        if (have_ && distM > lastD_ + 80) endCamera();                // the next camera
        lastD_ = distM;
        double he, hn;
        if (distM < kMinM || distM > kMaxM || !course(he, hn)) return;
        have_ = true;
        v_ = v;
        const Fix& me = track_.back().p;
        const double tol = kTolM + 1.5 * v;                           // position and distance up to 1.5 s apart
        const double far = distM + tol, near = distM * kBend - tol;
        std::vector<size_t> now;
        if (!rounds_) {
            const double dLat = far / 111320.0;
            for (size_t i = db_.firstFrom(me.lat - dLat); i < db_.size() && db_.at(i).lat <= (me.lat + dLat) * 1e6; ++i)
                if (fits(me, i, he, hn, near, far)) now.push_back(i);
        } else {
            for (size_t k = 0; k < cand_.size(); ++k)
                if (fits(me, cand_[k], he, hn, near, far)) now.push_back(cand_[k]);
        }
        cand_.swap(now);
        ++rounds_;
        // the one whose distance is nearest the announced one (2026-12-11: shown when the candidates disagree)
        best_ = -1;
        double bestOff = 1e9;
        for (size_t k = 0; k < cand_.size(); ++k) {
            double e, n;
            offsetM(me, db_.pos(cand_[k]), e, n);
            const double off = fabs(sqrt(e * e + n * n) - distM);
            if (off < bestOff) { bestOff = off; best_ = (int)cand_[k]; }
        }
    }

    void endCamera() { v_ = 0; have_ = false; rounds_ = 0; lastD_ = 0; cand_.clear(); best_ = -1; }

    // km/h, 0 = not known. Candidates with different limits: the nearest one's (user 2026-12-11: the very first rule,
    // a limit always, the nearby camera's, instead of none).
    int limit() const {
        if (rounds_ < kRounds || cand_.empty()) return 0;
        const unsigned l = db_.at(cand_[0]).limit;
        for (size_t k = 1; k < cand_.size(); ++k)
            if (db_.at(cand_[k]).limit != l) return best_ >= 0 ? (int)db_.at(best_).limit : 0;
        return (int)l;
    }
    size_t candidates() const { return cand_.size(); }
    // the list camera behind limit() (its kind for the HUD text), -1 = none
    int pickIdx() const {
        if (limit() <= 0) return -1;
        return best_ >= 0 ? best_ : (int)cand_[0];
    }

private:
    struct Pt { Fix p; double t; };

    // the direction of travel over the last 20 m or more (unit vector east, north)
    bool course(double& he, double& hn) const {
        for (size_t i = track_.size(); i-- > 1;) {
            double e, n;
            offsetM(track_[i - 1].p, track_.back().p, e, n);
            const double l = sqrt(e * e + n * n);
            if (l >= 20) { he = e / l; hn = n / l; return true; }
        }
        return false;
    }

    bool fits(const Fix& me, size_t i, double he, double hn, double near, double far) const {
        // 2026-12-13 road test (user): at 141-147 km/h on a motorway the phone's camera matched two school-zone 30 cameras
        // of a road beside it. At 80 km/h and more, 30 and 50 cameras are left out (the user's own rule of 2026-12-11).
        // Not for a camera whose road is known (user 2026-12-23): onRoad() keeps the roads beside out, and a car this fast on a
        // 50 road needs it most.
        if (v_ * 3.6 >= kFastKmh && db_.at(i).limit <= 50 && !db_.hasRoad(i)) return false;
        if (!db_.facing(i, he, hn)) return false;                     // the other carriageway (CAM3)
        double e, n;
        offsetM(me, db_.pos(i), e, n);
        const double s = sqrt(e * e + n * n);
        if (s > far || s < near) return false;
        if (db_.hasRoad(i) && s > 60 && s < 900) return db_.onRoad(i, -e, -n, he, hn) >= 0;
        return s < 60 || (e * he + n * hn) >= 0.5 * s;                // within 60 degrees of the course
    }

    static const int kFastKmh = 80;
    static const int kMinM = 60;         // nearer: the last result stays
    static const int kMaxM = 1500;
    static const int kTolM = 50;
    static const int kRounds = 3;        // this many positions in a row must agree
    static constexpr double kBend = 0.8; // the straight line is at least this part of the road's length

    const CamDb& db_;
    std::vector<Pt> track_;
    std::vector<size_t> cand_;
    int best_;
    bool have_;
    double v_;
    int rounds_;
    double lastD_;
};

// The cameras around the car by GPS alone, with or without Android Auto (user 2026-12-11):
//   - every list camera within kRangeM (3 km) is followed from one position to the next;
//   - one whose distance shrinks is "coming closer"; one that grew kPassedM past its nearest point is passed and stays out
//     until the car comes kBackM closer to it again (a U-turn);
//   - the ones coming closer, nearest first, are slots 1..4;
//   - announced: the first slot within 1 km at 80 km/h and more (30 and 50 limits left out then: side roads, school zones
//     beside a fast road). By the road's limit (user 2026-12-24): 600 m up to 80, 1 km at 90, 1.1 km from 100. Once announced it stays until it is passed or more than kHoldM away.
// Either carriageway's camera can come closer with the police list (no usable direction); with the EVO map's (CAM3) only one
// that watches the car's direction.
class CamRank {
public:
    struct Slot { size_t idx; double d; };
    enum { kSlots = 4 };

    explicit CamRank(const CamDb& db) : db_(db) { reset(); }

    void reset() { seen_.clear(); slots_.clear(); ann_ = -1; annD_ = 0; haveLast_ = false; v_ = -1; dt_ = 0; }

    // a new position (about once a second)
    void fix(const Fix& me, double now) {
        lastT0_ = haveLast_ ? lastT_ : now;
        dt_ = now - lastT0_;
        if (haveLast_) {                                              // the speed from the positions, for when the car's is missing
            double e, n;
            offsetM(last_, me, e, n);
            const double dt = now - lastT_, m = sqrt(e * e + n * n);
            if (dt > kGapS || m > 100 + 70 * dt) { seen_.clear(); track_.clear(); ann_ = -1; v_ = -1; }   // a gap or a jump: start again
            else if (dt >= 0.5) v_ = v_ < 0 ? m / dt : (v_ + m / dt) / 2;
        }
        last_ = me; lastT_ = now; haveLast_ = true;
        track_.push_back(me);
        if (track_.size() > 12) track_.erase(track_.begin());
        double he = 0, hn = 0;                                        // the course over the last 20 m or more
        bool course = false;
        for (size_t i = track_.size(); i-- > 1 && !course;) {
            double e, n;
            offsetM(track_[i - 1], me, e, n);
            const double l = sqrt(e * e + n * n);
            if (l >= 20) { he = e / l; hn = n / l; course = true; }
        }
        std::vector<Seen> next;
        const double dLat = kRangeM / 111320.0;
        size_t o = 0;
        for (size_t i = db_.firstFrom(me.lat - dLat); i < db_.size() && db_.at(i).lat <= (me.lat + dLat) * 1e6; ++i) {
            double e, n;
            offsetM(me, db_.pos(i), e, n);
            const double d = sqrt(e * e + n * n);
            if (d > kRangeM) continue;
            Seen s;
            s.on = 0; s.road = d; s.roadNow = false;
            s.idx = i; s.d = d; s.minD = d; s.maxD = d; s.rate = 0; s.closer = false; s.passed = false;
            while (o < seen_.size() && seen_[o].idx < i) ++o;          // both in list order
            if (o < seen_.size() && seen_[o].idx == i) {
                const Seen& p = seen_[o];
                s.closer = p.closer;
                s.passed = p.passed;
                s.minD = d < p.minD ? d : p.minD;
                s.maxD = d > p.maxD ? d : p.maxD;
                const double dt = now - lastT0_;
                s.rate = dt > 0.3 ? (p.rate + (p.d - d) / dt) / 2 : p.rate;   // how fast it comes closer, m/s
                // coming closer, and ahead near the course line (off it by kSideM, or 15% of the way for bends): on the
                // road ahead, not a side street's
                if (v_ >= kMovingMs && course) {
                    const double along = e * he + n * hn, side = fabs(e * hn - n * he);
                    s.closer = db_.facing(i, he, hn) && s.rate > 0.3 * v_ && along > 0 && side <= (kSideM > 0.15 * along ? kSideM : 0.15 * along);
                }
                if (db_.hasRoad(i)) {                                  // the EVO map: on its road twice in a row, and going
                    const double r = course && d <= kFarM + 100 ? db_.onRoad(i, -e, -n, he, hn) : -1;
                    s.roadNow = r >= 0;
                    s.on = s.roadNow ? (p.on < 0 ? 1 : p.on < 9 ? p.on + 1 : 9) : p.on > 0 ? -1 : p.on < 0 && p.on > -6 ? p.on - 1 : 0;
                    s.closer = v_ >= kMovingMs ? s.on >= 2 : p.closer;
                    s.road = s.roadNow ? r : s.on ? p.road - (v_ > 0 ? v_ * dt : 0) : d;   // off it for a moment: by the speed
                    if (!s.roadNow && s.road < 0) s.road = 0;
                }
                if (!s.roadNow && d > p.d + kStepM && d > s.minD + kPassedM) { s.closer = false; s.passed = true; s.maxD = d; }
                if (s.passed && d < s.maxD - kBackM) { s.passed = false; s.minD = d; }
            }
            next.push_back(s);
        }
        seen_.swap(next);
        slots_.clear();
        for (size_t k = 0; k < seen_.size(); ++k)
            if (seen_[k].closer && !seen_[k].passed) {
                Slot sl; sl.idx = seen_[k].idx; sl.d = seen_[k].road;
                size_t at = slots_.size();
                while (at > 0 && slots_[at - 1].d > sl.d) --at;
                slots_.insert(slots_.begin() + at, sl);
                if (slots_.size() > kSlots) slots_.pop_back();
            }
    }

    // the speed to use: the car's (km/h, below 0 = not known) or the positions'
    void decide(int carKmh) {
        const double kmh = carKmh >= 0 ? carKmh : v_ >= 0 ? v_ * 3.6 : 0;
        const bool fast = kmh >= kFastKmh;
        int pick = -1;
        double pickD = 0;
        for (size_t k = 0; k < slots_.size() && pick < 0; ++k) {     // the first slot that may be announced
            const int lim = db_.at(slots_[k].idx).limit;
            // How early: by the road's limit, not the car's speed (user 2026-12-23). The car is on the camera's own road, so the
            // camera's limit is the road's. Without the road (police list): the car's speed, as before.
            const bool road = db_.hasRoad(slots_[k].idx);
            if (!road && fast && (lim == 30 || lim == 50)) continue;
            if (slots_[k].d <= howEarlyM(road ? lim : kmh)) { pick = (int)slots_[k].idx; pickD = slots_[k].d; }
        }
        // The announced one stays until passed or far, unless another comes nearer. Road test 2026-12-12 (user): after a
        // camera the HUD did not go back to the guidance, and a camera the car turned away from stayed on. So it also goes
        //   - at kArriveM from it (30 m; HUD264_CAM_END_M): the guidance comes back as the car reaches the camera;
        //   - kAwayM farther than its nearest since the announcement: moving away (another street).
        // A camera let go this way counts as passed: back only when the car comes kBackM nearer to it again.
        if (ann_ >= 0) {
            for (size_t k = 0; k < seen_.size(); ++k)
                if ((int)seen_[k].idx == ann_) {
                    Seen& s = seen_[k];
                    const bool road = db_.hasRoad(s.idx);
                    if (s.road < annMin_) annMin_ = s.road;
                    // out of the slots (not coming closer, off the course line) for kOffS of driving: turned away
                    if (s.closer) annOff_ = 0; else if (kmh / 3.6 >= kMovingMs) annOff_ += dt_;
                    const bool arrived = s.road <= arriveM_;
                    const bool away = arrived || ((!road || s.roadNow) && s.road > annMin_ + kAwayM) || annOff_ >= (road ? kOffRoadS : kOffS);
                    if (away && !s.passed) { s.passed = true; s.closer = false; s.maxD = s.d; ++letGo_; }
                    if (arrived) {                                    // its twin (the other direction, same place) too
                        const Fix at = db_.pos(s.idx);
                        for (size_t j = 0; j < seen_.size(); ++j) {
                            double e, n;
                            offsetM(at, db_.pos(seen_[j].idx), e, n);
                            if (j != k && !seen_[j].passed && e * e + n * n <= kTwinM * kTwinM) {
                                seen_[j].passed = true; seen_[j].closer = false; seen_[j].maxD = seen_[j].d;
                            }
                        }
                        if (pick >= 0) {                              // and not picked again this round
                            double e, n;
                            offsetM(at, db_.pos((size_t)pick), e, n);
                            if (e * e + n * n <= kTwinM * kTwinM) pick = -1;
                        }
                    }
                    const bool keep = !s.passed && s.road <= kHoldM && (pick < 0 || pick == ann_ || pickD >= s.road);
                    if (keep) { annD_ = s.road; return; }
                    break;
                }
            if (pick == ann_) pick = -1;                              // let go this round: not taken again at once
        }
        if (pick >= 0 && pickD <= arriveM_) pick = -1;                 // first seen inside the end distance: not shown
        if (pick >= 0 && pick != ann_) { annMin_ = pickD; annOff_ = 0; }
        ann_ = pick;
        annD_ = pickD;
    }
    unsigned letGo() const { return letGo_; }

    const std::vector<Slot>& slots() const { return slots_; }
    bool announced(size_t& idx, double& d) const { if (ann_ < 0) return false; idx = (size_t)ann_; d = annD_; return true; }
    // on camera i's road at the last positions, or a few seconds ago (section.hpp: as it is passed)
    bool wasOnRoadOf(int i) const {
        for (size_t k = 0; k < seen_.size(); ++k) if ((int)seen_[k].idx == i) return seen_[k].on != 0;
        return false;
    }
    double speedKmh() const { return v_ < 0 ? -1 : v_ * 3.6; }
    double lastFix() const { return haveLast_ ? lastT_ : -1e9; }

    static const int kGapS = 8;              // seconds without a position: start again (own F10: one every 2 s, some missing)
    static const int kRangeM = 3000;
    static const int kFastKmh = 80, kFarM = 1100, kHoldM = 1200;
    static int howEarlyM(double kmh) { return kmh >= 100 ? kFarM : kmh > 80 ? 1000 : 600; }

private:
    struct Seen { size_t idx; double d, minD, maxD, rate; bool closer, passed; int on; double road; bool roadNow; };   // road: metres to drive (d without a road)
    static constexpr double kStepM = 1.5;   // farther by more than this from one position to the next
    static constexpr double kMovingMs = 1.5; // slower (stopped at a light): the slots stay as they were
    static const int kSideM = 35;
    static const int kPassedM = 25;          // this far past the nearest point: passed (GPS noise is about 8 m)
    static const int kBackM = 60;            // a passed one this much nearer again: coming back to it
    static const int kAwayM = 30;            // the announced one this much farther than its nearest: moving away
    static const int kOffS = 10;             // seconds of driving with the announced one out of the slots
    static const int kOffRoadS = 4;          // the same when the list has the camera's road
    static const int kTwinM = 60;            // cameras this close to the one reached go with it

    const CamDb& db_;
    std::vector<Seen> seen_;
    std::vector<Slot> slots_;
    std::vector<Fix> track_;
    int ann_;
    double annD_, lastT_, lastT0_, v_, dt_;
    double annMin_ = 0, annOff_ = 0;
    double arriveM_ = endEnvM();
    static double endEnvM() { const char* c = getenv("HUD264_CAM_END_M"); return c && *c ? atof(c) : 30; }
    unsigned letGo_ = 0;
    Fix last_;
    bool haveLast_;
};

// the car's position as the phone gets it (car_pos.h, user 2026-12-24: the HUD and the phone were 20 m apart); never writes
class NavGps {
public:
    NavGps() { car_pos_init(&car_); }

    // true once per new position
    bool poll(double now, Fix& out) {
        if (!car_pos_poll(&car_, (long long)(now * 1000))) return false;
        out = Fix(car_.lat, car_.lon);
        return true;
    }

    // only for limit_test.cpp's recordings: the position alone (202). What is in the ring at the first look may be old
    static bool newest(const unsigned char* m, unsigned& seq, bool& seen, Fix& out) {
        const unsigned cap = le32(m + 12);
        if (cap == 0 || cap > kSize - kData) return false;
        unsigned best = 0, at = 0;
        for (unsigned k = 0; k < 1024; ++k) {
            const unsigned o = le32(m + 20 + 8 * k), l = le32(m + 24 + 8 * k);
            if (l < 28 || l > 4096 || o >= cap || o + l > cap) continue;
            const unsigned char* t = m + kData + o;
            if (t[8] != 0x02 || t[9] != 0x30 || t[10] != 0xCD || t[11] != 0x01 || t[12] != 0x02 || t[13] != 0x02 || t[14] != 0x0C) continue;
            const unsigned s = le32(t + 4);
            if (s > best) { best = s; at = o; }
        }
        if (!best || best == seq) return false;
        unsigned char b[28];
        memcpy(b, m + kData + at, sizeof(b));
        if (le32(b + 4) != best || b[10] != 0xCD || b[12] != 0x02 || b[13] != 0x02) return false;   // overwritten meanwhile
        const double lon = (be32(b + 20) - 2147483648.0) / 3600000.0, lat = (be32(b + 24) - 2147483648.0) / 3600000.0;
        const bool first = !seen || best < seq;
        seq = best;
        seen = true;
        if (first || lat < 32 || lat > 39.5 || lon < 124 || lon > 132.5) return false;
        out = Fix(lat, lon);
        return true;
    }

private:
    static const unsigned kSize = 0x82014, kData = 0x2014;
    static unsigned le32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
    static double be32(const unsigned char* p) { return p[0] * 16777216.0 + p[1] * 65536.0 + p[2] * 256.0 + p[3]; }

    struct car_pos car_;
};

#endif
