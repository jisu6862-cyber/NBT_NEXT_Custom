// cam_track.hpp - keeps the phone's camera alerts apart from the turn guidance (hud264)
//
// The Korean apps (TMAP, Naver) have no camera message in Android Auto. They alternate the one step they send: the turn,
// and for 2-3 s a type 2 (NAME_CHANGE) step:
//   - named: the road text is the camera's kind (hud-text.sh's list, from drives up to 2026-12-06; also while the step
//     itself is a type 2, as on a motorway)
//   - unnamed: the turn's road text with a distance of its own (2026-12-09: turn 474 m, then 155, 139, then turn 407; 968,
//     then 95, 77, then 914), which the driver saw as the speed camera's
//   - a notice: another text (a sign's place name, a tunnel) nearer than the turn. The turn stays, the notice is not shown
//   - the turn's own distance, about 0.7 s old (2026-12-08 11:12: 671, then 663, 636, 591, then 563): no camera
// The step and its distance come in two messages: a phase can start and end with the turn's distance under type 2.
//
// apply() returns what to show: always the turn, its distance carried on by the measured speed while something else is on
// the air, and while a camera is known its kind and distance in front of the road text.
#ifndef HUD264_CAM_TRACK_HPP
#define HUD264_CAM_TRACK_HPP

#include <stdio.h>
#include <string>
#include <vector>

struct Nav {
    unsigned seq;
    int status, type, type2, unit;
    long long angle, dist_m;
    bool has_angle;
    std::string dist_text, road, road2, lanes;
    Nav() : seq(0), status(0), type(0), type2(-1), unit(0), angle(0), dist_m(-1), has_angle(false) {}
};

class CamTrack {
public:
    CamTrack() { reset(); }

    void reset() {
        haveTurn_ = haveCam_ = inCam_ = false;
        turnM_ = turnT_ = turnSeenT_ = camM_ = camT_ = camSeenT_ = v_ = 0;
        car_ = false;
        limit_ = 0;
        roads_.clear();
    }

    bool camera() const { return haveCam_; }
    bool mobile() const { return haveCam_ && (camName_.find("이동식") != std::string::npos || camName_.find("박스형") != std::string::npos); }
    double cameraM(double now) const { return haveCam_ ? camAt(now) : -1; }
    const std::string& cameraName() const { return camName_; }        // the phone's own name ("박스형", ...), else "카메라"
    void limit(int kmh) { limit_ = kmh; }                             // the camera's, from the police list; 0 = not known
    int shownLimit() const { return haveCam_ ? limit_ : 0; }          // the limit in the road text now (the HUD's sign)

    // the car's own speed, before each apply(); below 0 = not known: measured from the distances instead
    void carSpeed(double kmh) {
        car_ = kmh >= 0;
        if (car_) v_ = kmh / 3.6;
    }

    Nav apply(const Nav& n, double now) {
        if (n.status != 1 && n.status != 3) { reset(); return n; }
        const Kind kind = kindOf(n, now);
        if (kind == kTurn) {
            sampleTurn(n, now);
            inCam_ = false;
            dropPassed(now);
            Nav out = n;
            out.road = label(now) + n.road;
            return out;
        }
        if (!haveTurn_) return n;                                     // a camera before any turn: shown as it came
        const double d = (double)n.dist_m, off = dist(d, turnAt(now));
        const double near = kNearM + v_ + (n.unit == 2 ? 1000 : n.unit == 3 ? 100 : 0);   // km texts are rounded
        Nav out = turn_;
        out.seq = n.seq;
        out.status = n.status;
        const bool cams = haveCam_ && dist(d, camAt(now)) < off;      // nearer to the camera already known
        const bool fresh = kind == kNamed && !inCam_;                 // a named camera may be right at the turn
        if (n.dist_m == turn_.dist_m || (!cams && !fresh && off <= near)) {
            if (n.dist_m != turn_.dist_m) {                           // the turn's own distance under type 2
                turnM_ = d;
                turnT_ = now;
            }
            out.dist_m = n.dist_m;
            out.dist_text = n.dist_text;
            out.unit = n.unit;
        } else {
            if (kind != kNotice) {
                if (inCam_) speed(camM_ - d, now - camT_);
                if (!haveCam_ || d > camAt(now) + 80) limit_ = 0;     // another camera
                camM_ = d;
                camT_ = camSeenT_ = now;
                if (kind == kNamed) camName_ = n.road;
                else if (!cams) camName_ = "카메라";                 // else the known camera's distance before its name
                haveCam_ = inCam_ = true;
            }
            if (turn_.unit == 1) format(turnAt(now), turn_.unit, out);      // a km text stays as the phone sent it
        }
        dropPassed(now);
        out.road = label(now) + turn_.road;
        return out;
    }

private:
    enum Kind { kTurn, kNamed, kUnnamed, kNotice };

    static double dist(double a, double b) { return a > b ? a - b : b - a; }

    static bool namesCamera(const std::string& s) {
        static const char* const k[] = { "단속", "박스형", "과속", "카메라", "이동식", "신호위반" };
        for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); ++i)
            if (s.find(k[i]) != std::string::npos) return true;
        return false;
    }

    Kind kindOf(const Nav& n, double now) const {
        if (n.type != 2 || n.dist_m < 0) return kTurn;
        if (namesCamera(n.road)) return kNamed;
        if (!haveTurn_) return kTurn;
        const double turn = turnAt(now), d = (double)n.dist_m;
        bool ours = false;
        for (size_t i = 0; i < roads_.size(); ++i) ours = ours || roads_[i] == n.road;
        if (turn_.type == 2)                                          // only a distance far below the step's tells
            return ours && now - turnSeenT_ <= kTurnGoneS && d <= kUnnamedMaxM && turn > d + 300 + 10 * v_ ? kUnnamed : kTurn;
        if (ours) return now - turnSeenT_ <= kTurnGoneS ? kUnnamed : kTurn;
        return now - turnSeenT_ <= kNoticeS && turn > kNearM + v_ && d <= turn ? kNotice : kTurn;
    }

    void dropPassed(double now) {
        if (haveCam_ && (camAt(now) <= 0 || now - camSeenT_ > kCamGoneS)) haveCam_ = false;
    }
    void sampleTurn(const Nav& n, double now) {
        const bool same = haveTurn_ && n.type == turn_.type;
        if (!same) roads_.clear();
        bool known = false;
        for (size_t i = 0; i < roads_.size(); ++i) known = known || roads_[i] == n.road;
        if (!known) {
            if (roads_.size() >= 6) roads_.erase(roads_.begin());
            roads_.push_back(n.road);
        }
        const double dt = now - turnT_;
        // an unchanged distance is a step message without a new position, unless it lasts: then the car stands
        const bool repeat = same && n.dist_m == turn_.dist_m && !inCam_ && dt < 1.5;
        if (same && !repeat && !inCam_ && n.unit == 1 && turn_.unit == 1) speed(turnM_ - (double)n.dist_m, dt);
        turn_ = n;
        haveTurn_ = n.dist_m >= 0;
        turnSeenT_ = now;
        if (!repeat) { turnM_ = (double)n.dist_m; turnT_ = now; }
    }

    void speed(double metres, double s) {
        if (car_ || s < 0.5 || s > 4 || metres < 0 || metres / s > 70) return;
        v_ = v_ > 0 ? (v_ + metres / s) / 2 : metres / s;
    }

    double turnAt(double now) const { double m = turnM_ - v_ * (now - turnT_); return m > 0 ? m : 0; }
    double camAt(double now) const { return camM_ - v_ * (now - camT_); }

    static void format(double m, int unit, Nav& out) {
        char b[24];
        if (unit == 1 || m < 1000) {
            out.dist_m = (long long)(m + 0.5);
            out.unit = 1;
            snprintf(b, sizeof(b), "%d", (int)(m + 0.5));
        } else {
            const int t = (int)(m / 100 + 0.5);          // tenths of a km
            out.dist_m = t * 100;
            out.unit = 3;
            if (t % 10) snprintf(b, sizeof(b), "%d.%d", t / 10, t % 10);
            else snprintf(b, sizeof(b), "%d", t / 10);
        }
        out.dist_text = b;
    }

    std::string label(double now) const {
        if (!haveCam_) return std::string();
        char b[32];
        const double m = camAt(now);
        if (m >= 1000) snprintf(b, sizeof(b), " %d.%dkm ", (int)(m / 1000), (int)(m / 100) % 10);
        else snprintf(b, sizeof(b), " %dm ", m < 10 ? 10 : (int)(m / 10) * 10);
        // 2026-12-11: a mobile() rule (no limit on 이동식/박스형) was tried and rolled back at the user's request
        if (limit_ <= 0) return camName_ + b;
        char l[24];
        snprintf(l, sizeof(l), "제한%d", limit_);                     // instead of the kind: the HUD's line is short
        return std::string(l) + b;
    }
    static const int kNearM = 30;        // a type 2 distance this near the turn's (plus 1 s of driving) is the turn's own
    static const int kCamGoneS = 5;      // the turn alone this long (its phases are 2 s): the camera is over
    static const int kTurnGoneS = 15;    // type 2 alone this long: it is the step itself
    static const int kNoticeS = 5;       // the same for a text of its own (hud-text.sh's 5 s)
    static const int kUnnamedMaxM = 2000;

    Nav turn_;
    std::string camName_;
    bool haveTurn_, haveCam_, inCam_, car_;
    int limit_;
    double turnM_, turnT_, turnSeenT_, camM_, camT_, camSeenT_, v_;
    std::vector<std::string> roads_;
};

#endif
