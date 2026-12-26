// road_limit.hpp - the posted limit of the road at a camera that only the phone knows (hud264, user 2026-12-23)
// roads.bin comes from the state's node-link map (its.go.kr/nodelink, MAX_SPD), made by road_pack.cpp:
//   "ROD1", u32 rows, u32 columns, then rows * columns + 1 x u32 = the first piece of each cell, then the pieces, 10 bytes each:
//   {u16 x, u16 y, i16 dx, i16 dy, u8 limit km/h (0 = not known), u8 road rank}: a straight piece of a one-way road, in the way the
//   traffic goes; cells of 0.02 degree from 33 N 124 E, 65536 units per cell. A piece lies in the cell it starts in, up to kPieceM long.
// Only the cells around the car are read, and only while such a camera is ahead. From the car's place the road is followed for the metres to
// the camera, straightest on. road_test.cpp compares the result with the EVO cameras' own limits.
#ifndef HUD264_ROAD_LIMIT_HPP
#define HUD264_ROAD_LIMIT_HPP

#include <algorithm>
#include "cam_limit.hpp"

struct RoadPiece { unsigned short x, y; short dx, dy; unsigned char limit, rank; };   // 10 bytes

static const double kRoadCell = 0.02, kRoadLat0 = 33, kRoadLon0 = 124;
static const int kPieceM = 250;

class RoadLimit {
public:
    RoadLimit() : f_(NULL), rows_(0), cols_(0), row_(-9), col_(-9) {}
    ~RoadLimit() { if (f_) fclose(f_); }

    bool load(const char* path) {
        f_ = fopen(path, "rb");
        char m[4];
        if (f_ && fread(m, 1, 4, f_) == 4 && !memcmp(m, "ROD1", 4) && fread(&rows_, 4, 1, f_) == 1 && fread(&cols_, 4, 1, f_) == 1 &&
            rows_ > 0 && rows_ <= 1000 && cols_ > 0 && cols_ <= 1000) return true;
        if (f_) fclose(f_);
        f_ = NULL;
        return false;
    }

    // a new position, once a second
    void fix(const Fix& p, double now) {
        if (!f_) return;
        if (!track_.empty()) {
            double e, n;
            offsetM(track_.back(), p, e, n);
            if (now - last_ > 5 || e * e + n * n > 1e6) track_.clear();          // a gap or a jump
        }
        last_ = now;
        track_.push_back(p);
        if (track_.size() > 16) track_.erase(track_.begin());
    }

    // km/h of the road `ahead` metres in front of the car, 0 = not known: what most of the last positions say
    int limit(double ahead) {
        if (!f_ || ahead < 0) return 0;
        int v[kVotes], n = 0;
        double back = 0;
        for (size_t i = track_.size(); i-- > 1 && n < kVotes;) {
            double he = 0, hn = 0;
            for (size_t k = i; k-- > 0;) {                            // the course over the last 20 m or more
                double e, m;
                offsetM(track_[k], track_[i], e, m);
                const double l = sqrt(e * e + m * m);
                if (l >= 20) { he = e / l; hn = m / l; break; }
            }
            if (he == 0 && hn == 0) break;
            v[n++] = at(track_[i], he, hn, ahead + back);
            double e, m;
            offsetM(track_[i - 1], track_[i], e, m);
            back += sqrt(e * e + m * m);
        }
        for (int i = 0; i < n; ++i) {
            int c = 0;
            for (int k = 0; k < n; ++k) c += v[k] == v[i];
            if (c * 2 > n && c >= 2) return v[i];
        }
        return 0;
    }

private:
    struct Near {                                                     // lat, lon: the corner of its cell; y: where it starts
        RoadPiece p; double lat, lon, y;
        bool operator<(const Near& o) const { return y < o.y; }
    };

    // the limit of the road `ahead` metres on from p for a car going (he, hn); 0 = no road, or a road without a limit
    int at(const Fix& p, double he, double hn, double ahead) {
        const int r = (int)((p.lat - kRoadLat0) / kRoadCell), c = (int)((p.lon - kRoadLon0) / kRoadCell);
        const double u = (p.lat - kRoadLat0) / kRoadCell - row_, w = (p.lon - kRoadLon0) / kRoadCell - col_;
        if (u < -0.3 || u > 1.3 || w < -0.3 || w > 1.3) read(r, c);   // read again only well outside: the cells around reach 1 km further
        const double my = kRoadCell / 65536 * 111320, mx = my * cos(p.lat * 0.017453292519943295);
        double best = 1e9;
        int on = -1;
        double left = 0;                                              // metres to the end of the piece
        for (size_t i = 0; i < near_.size(); ++i) {
            const Near& q = near_[i];
            const double dx = q.p.dx * mx, dy = q.p.dy * my, l2 = dx * dx + dy * dy;
            if (l2 < 1) continue;
            const double x = (p.lon - q.lon) / kRoadCell * 65536 * mx - q.p.x * mx, y = (p.lat - q.lat) / kRoadCell * 65536 * my - q.p.y * my;
            double t = (x * dx + y * dy) / l2;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            const double s = sqrt((x - t * dx) * (x - t * dx) + (y - t * dy) * (y - t * dy)), a = (he * dx + hn * dy) / sqrt(l2);
            if (s > kOffM || a < 0.85) continue;
            const double score = s + (1 - a) * 100;
            if (score < best) { best = score; on = (int)i; left = (1 - t) * sqrt(l2); }
        }
        if (on < 0) return 0;
        for (int step = 0; left < ahead && step < 200; ++step) {      // on along the road, straightest on
            const Near& q = near_[on];
            const double ex = (q.lon + (q.p.x + q.p.dx) * kRoadCell / 65536), ey = (q.lat + (q.p.y + q.p.dy) * kRoadCell / 65536);
            const double l = sqrt(q.p.dx * mx * q.p.dx * mx + q.p.dy * my * q.p.dy * my);
            int next = -1;
            double top = 0.5;
            Near low = q;
            low.y = ey - 12 / 111320.0;                               // the pieces are sorted by where they start
            for (size_t i = std::lower_bound(near_.begin(), near_.end(), low) - near_.begin(); i < near_.size() && near_[i].y <= ey + 12 / 111320.0; ++i) {
                const Near& w = near_[i];
                const double x = (w.lon + w.p.x * kRoadCell / 65536 - ex) * mx / kRoadCell * 65536;
                if (x > 12 || x < -12 || (int)i == on) continue;
                const double k = sqrt(w.p.dx * mx * w.p.dx * mx + w.p.dy * my * w.p.dy * my);
                if (k < 0.5 || l < 0.5) continue;
                const double a = (q.p.dx * mx * w.p.dx * mx + q.p.dy * my * w.p.dy * my) / k / l + (w.p.rank == q.p.rank ? 0.1 : 0);
                if (a > top) { top = a; next = (int)i; }
            }
            if (next < 0) break;
            on = next;
            const Near& w = near_[on];
            left += sqrt(w.p.dx * mx * w.p.dx * mx + w.p.dy * my * w.p.dy * my);
        }
        return near_[on].p.limit;
    }

    void read(int r, int c) {
        near_.clear();
        row_ = r; col_ = c;
        for (int i = r - 1; i <= r + 1; ++i) for (int k = c - 1; k <= c + 1; ++k) {
            if (i < 0 || k < 0 || i >= (int)rows_ || k >= (int)cols_) continue;
            unsigned a[2];
            if (fseek(f_, 12 + 4L * (i * cols_ + k), SEEK_SET) || fread(a, 4, 2, f_) != 2 || a[1] < a[0] || a[1] - a[0] > 200000) continue;
            std::vector<RoadPiece> v(a[1] - a[0]);
            if (v.empty() || fseek(f_, 12 + 4L * (rows_ * cols_ + 1) + 10L * a[0], SEEK_SET) || fread(&v[0], 10, v.size(), f_) != v.size()) continue;
            for (size_t j = 0; j < v.size(); ++j) {
                Near q = { v[j], kRoadLat0 + i * kRoadCell, kRoadLon0 + k * kRoadCell, 0 };
                q.y = q.lat + q.p.y * kRoadCell / 65536;
                near_.push_back(q);
            }
        }
        std::sort(near_.begin(), near_.end());
    }

    static const int kOffM = 30;
    static const int kVotes = 5;
    FILE* f_;
    unsigned rows_, cols_;
    int row_, col_;
    std::vector<Near> near_;
    std::vector<Fix> track_;
    double last_;
};

#endif
